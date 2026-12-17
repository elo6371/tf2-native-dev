## v0.1 正式版发布：四大主题+圣诞常青藤外框彩灯、极简 .analysis 缓存、cp_gullywash_f9 卷帘门修复与 main.cpp 彻底拆分（2026-12-17 全部完成）
- [x] **`cp_gullywash_f9` 卷帘门错位根因修复（`main_frame_entities.h`）**：实测确认 `models/props_well/main_entrance_door.mdl`（`prop_blu_basegate` / `prop_blu_basegate1`）与 `models/props_gameplay/door_slide_large_dynamic.mdl` 的 VVD 顶点与 `bone[0]` 均采用 Y-up 模型空间，此前未做 Y-up→Source Z-up 基变换且 `main_entrance_door` 漏掉蒙皮分支。现已对两者应用基变换并将 `main_entrance_door` 纳入动态门蒙皮链路，`cp_gullywash_f9.dem` tick 2352 真机抓帧 `EXIT_CODE=0` 验证通过。
- [x] **圣诞节主题外框升级（常青藤缠绕电线彩灯 + 工作区/播放器双端左上角卡通圣诞帽 TF2 Logo）**：`ui_christmas_decor.h` 重写最外框 `10.2*s` 区域为常青藤蔓 + 缠绕深色电线 + 叶片簇 + 灯座 + 5 色闪烁彩灯，零遮挡内部内容；`ui_d2d.cpp` 在工作区（`ShellStage::Startup`）与播放器（`ShellStage::Workspace`）双端最外框左上角均绘制卡通风格圣诞帽 TF2 Logo，工作区标题同步右移防重叠，`d2d_shell_probe --self-test` 全项 `PASS`。
- [x] **Demo 缓存瘦身（仅保留紧凑 `.analysis`，停止写入 `.playback`，已分析 Demo 点击直开播放）**：新增 `DMA8` 紧凑分析缓存（MSZIP 压缩，仅保存异常帧 + 完整性 + 玩家名 + `DemoMatchStats` 对局数据），停止写入大体积 `.playback` 并通过 `pruneDemoCacheDirectory` 自动清理旧 `.playback`；在工作区点击已有 `.analysis` 缓存的最近 Demo 即刻命中并显示「已分析」与异常/对局数据，可直接点击「播放 DEMO」按需重建回放并进入 3D 播放器。
- [x] **`main.cpp` 彻底模块化拆分（4,594 行 -> 346 行，累计从 28,718 行压至 346 行，降幅 98.8%）**：本批再拆出 6 个高内聚子模块（`main_app_controls.h` 372L、`main_startup_init.h` 1,240L、`main_session_setup.h` 1,355L、`main_scene_setup.h` 849L、`main_viewmodel_init.h` 156L、`main_frame_effects.h` 288L），`main.cpp` 收敛为清晰入口编排层；`/W4 /WX` 零告警、`d2d_shell_probe --self-test` `PASS`、`gate-lint.sh` `PASS findings=0`，已同步桌面包 `TF2 Demo 播放器 20261216` 并推送 GitHub `origin` + 正式标签 `v0.1`。

## v0.1.8 双窗格独立弹出小窗、3P 切枪/装弹衔接修复与架构拆分（2026-12-16 全部完成）
- [x] **架构模块化拆分达标（main.cpp 28,718 行 -> 4,556 行，低于 5,000 行）**：Batch 8-9 拆出 12 个独立子系统模块（main_runtime_support.h 1,789L、main_d2d_callbacks.h 795L、main_window_proc.h 1,847L、main_cli_parse.h 1,253L、main_attach_supply.h 1,155L、main_map_load_stage.h 1,832L、main_gpu_reload.h 1,927L、main_metrics_diag.h 435L、main_frame_playback.h 1,407L、main_frame_entities.h 5,638L、main_frame_viewmodel.h 1,194L、main_frame_present.h 1,057L）；全套门禁通过（/W4 /WX 零告警、d2d_shell_probe 887/887 PASS、gate-lint findings=0、桌面真机 GUI 冒烟 ALIVE=True WS_MB=135.7），已同步至桌面发布目录。
- [x] **极速分析模式 + 显眼「对局数据」按钮（<=3s 冷分析、零信息丢失）**：点击「分析 Demo」启用 analysisOnlyMode（内存映射 indexDemoFile、跳过非分析 SendProp 与回放历史/音效/饰品/地图预加载、CTEFireBullets 完整保留、flat CSR tickSlices + 向量点积预筛），实测 19MB 冷分析 1.44s-1.57s（原 3.63s，22/22 异常行 + 12 玩家完整）、71MB 冷分析 2.96s（原 7.93s，44/44 异常行 + 12 玩家完整）；点击「播放 Demo」/ 异常行再按需调用 upgradeDemoSessionForPlayback 加载回放数据与地图（DPC6 缓存生效）；播放器顶栏「对局数据」按钮放宽显示阈值（>=760px、宽 92px）并以 TF2 暖橙高亮边框/底色突出。

- [x] **架构模块化推进（第七批：第一人称模型/武器网格与材质特效上传 + 3P 手势序列解析拆离 `wWinMain`）**
  - 扩展 `native/src/main_viewmodel.h` / `native/src/main_viewmodel.cpp`，迁出 `ViewModelMaterialReadings`、`ViewModelWeaponBodyCache`、`WeaponSwitchRuntime`、`ViewModelMeshLoaderConfig`、`ensureViewModelMesh`（含法线/自发光遮罩/Lightwarp LUT 解码上传）与 `ensureViewModelWeaponMesh`；
  - 扩展 `native/include/player_action_resolve.h`，迁出 `resolvePlayerGestureClip` 模板函数，替代 `wWinMain` 内 198 行 `gestureClipFor` 内联 lambda；
  - `native/src/main.cpp` 从 **25,406 行降至 24,873 行（首次跌破 25,000 行，单次净减 533 行；七批累计从 28,718 行净减 3,845 行）**；`/W4 /WX` 零警告通过，`d2d_shell_probe` `PASS (checks=887)`，`gate-lint.sh` `PASS (findings=0)`，真机 GUI 冒烟 `WS_MB=138.5` 并已同步桌面包。

- [x] **架构模块化推进（第六批：POV/旁观视角眼位解析、PVS 过滤与中继落位拆离 `main.cpp`）**
  - 新增 `native/include/camera_eye_resolve.h`（787 行，封装 `EyeOffsetReading`、`readEyeOffsetZ`、`kCameraEyeBackfillMaxTicks`、`CameraEyeRow`、`lookupCameraEyeRow`、`PovEye`、`applyCameraPovEye`、`resolvePovEye`、`filterGameplayFxOutOfPvs`、`readFollowEyeOffset`、`RelayEye`、`resolveRelayEye`、`relayTargetHasPose`、`SpectatorViewContext` 与 `placeSpectatorView`），通过显式参数与上下文结构解除对 `main.cpp` 全局状态的直接耦合；
  - `native/src/main.cpp` 从 **26,069 行降至 25,406 行（单次净减 663 行；六批累计从 28,718 行净减 3,312 行）**；`/W4 /WX` 零警告通过，`d2d_shell_probe` `PASS (checks=887)`，`gate-lint.sh` `PASS (findings=0)`，真机 GUI 冒烟 `WS_MB=100.1` 并已同步桌面包。

- [x] **架构模块化推进（第五批：动态刷体姿态与实体属性读取 + 地图/静态物件并行预载拆离 `main.cpp`）**
  - 新增 `native/include/dynamic_brush_pose.h`（278 行，拆离 `readIntSlot`、`readMapIntFast`、`readClrRenderRgba`、`readDynamicBrushAngles`、`readDynamicBrushModelIndex`、`parseDynamicBrushModelToken`、`serverClassMatchesDynamicBrush`、`dynamicBrushRotationRows`、`composeDynamicBrushPose`，零全局变量依赖）；
  - 新增 `native/include/map_prepare.h`（373 行，拆离 `PredecodedModelTexture`、`PrebuiltStaticPropModel`、`runParallelRange`、`PreparedPlaybackMap`、`MapPrepareConfig` 与 `preparePlaybackMap`）；
  - `native/src/main.cpp` 从 **26,615 行降至 26,069 行（单次净减 546 行；五批累计从 28,718 行净减 2,649 行）**；`/W4 /WX` 零警告通过，`d2d_shell_probe` `PASS (checks=887)`，`gate-lint.sh` `PASS (findings=0)`，真机 GUI 冒烟 `WS_MB=102.8` 并已同步桌面包。

- [x] **架构模块化推进（第四批：帧级世界绘制/描边通道/第一人称武器读数诊断拆离 `wWinMain`）**
  - 新增 `native/include/frame_trace_diag.h`（923 行，封装 `WorldDrawTraceContext`、`traceWorldDraw`、`traceOutlineDraw`、`ViewModelTraceConfig`、`viewModelResourceStatusText`、`viewModelAttachmentStatusText`、`writeViewModelReading`），零全局变量直接耦合；
  - `native/src/main.cpp` 从 **27,371 行降至 26,615 行（单次净减 756 行；四批累计从 28,718 行净减 2,103 行）**；`/W4 /WX` 零警告通过，`d2d_shell_probe` `PASS (checks=887)`，`gate-lint.sh` `PASS (findings=0)`，真机 GUI 冒烟 `WS_MB=97.7` 并已同步桌面包。

- [x] **架构模块化推进（第三批：世界面片/裁剪/空洞离线诊断拆离 `wWinMain`）**
  - 新增 `native/include/world_trace_diag.h`（1,107 行，含 `WorldTraceContext`、`WorldTraceProjection`、`buildWorldTraceProjection`、`projectMapPoint`、`windingFacesViewer`、`traceWorldFaces`、`traceWorldClipCapture`、`traceWorldHoles`），零全局变量依赖；
  - `native/src/main.cpp` 从 **28,412 行降至 27,371 行（单次净减 1,041 行，三批累计从 28,718 行净减 1,347 行）**；`/W4 /WX` 零警告通过，`d2d_shell_probe` `PASS (checks=887)`，`gate-lint.sh` `PASS (findings=0)`，真机 GUI 冒烟 `WS_MB=97.4` 并已同步桌面包。

- [x] **架构模块化推进（第二批：自由视角鼠标锁定 + 弹出双窗格拆离 `main.cpp`）**
  - 新增 `native/include/freecam_mouse_lock.h`（`FreeCamMouseLockState` 封装光标裁剪/隐藏、Raw Input 锁定、全屏捕获、`Alt` 临时切出/恢复及每帧同步状态机），清除 `main.cpp` 中 7 个散落全局状态变量；
  - 新增 `native/include/popout_dual_pane.h`（`PopoutDualPaneState`、`PopoutMessageCallbacks` 及 `popout::` 生命周期/置顶/标题格式化/右键模式菜单/消息分发），清除 `main.cpp` 中 8 个散落全局状态变量与完整 `popoutWindowProc` 样板；
  - `native/src/main.cpp` 从 **28,718 行降至 28,412 行（-306 行）**；`/W4 /WX` 零警告通过，`d2d_shell_probe` `PASS (checks=887)`，`gate-lint.sh` `PASS (findings=0)`，真机 GUI 冒烟 `WS_MB=97.3` 并已同步桌面包。
- [x] **弹出式双窗格小窗（默认始终置顶 + 右键模式菜单）**（`4cfddad0`）：`Renderer` 复用主 `ID3D11Device` 新增轻量化副 `IDXGISwapChain`（1x RTV+DSV，`SyncInterval=0` 防双 VSync 拖慢，隐藏/最小化跳过渲染）；左键工具栏「双窗格」直接弹/关小窗，右键打开「弹出小窗 / 内置分屏 / 关闭双窗格 / 小窗始终置顶」菜单；小窗交互与全屏模式一致（`Space` 切视角、`LMB/RMB` 切人、`WASD`+左键锁定+按住 `Alt` 切出鼠标、`P` 暂停、`Z/C/X` 调速）。
- [x] **3P 切枪取消装弹/开火衔接与全 9 兵种动作补齐 + `player_action_resolve.h` 模块拆分**：
  - 根因修复（`main.cpp` + `animation_gesture.h`）：新增 `resetGestureSlot`，切换武器（`weaponEntityIndex` 或 `weaponPoseFamily` 变化）时立即清空 `GestureSlot::AttackAndReload`，并在网络状态确认装弹打断（`reloadMode==0 && !inReload`）时及时结束残留 `Reload/ReloadLoop`，彻底解决士兵装火箭切近战仍播装弹动作穿帮。
  - 过渡修复（`animation_binding.cpp`）：提取 `applyAnimationActionLayer`，`applySequenceTransition` 的 outgoing 姿态同步叠加切枪前的 `old.action`，动作被取消时补 `0.12s` 骨骼级平滑淡出，消除动作硬弹回。
  - 全 9 兵种动作补齐与解耦（`native/include/player_action_resolve.h`）：从 `main.cpp` 抽离纯函数模块，统一 `isMeleeWeaponClassName` / `resolveWeaponPoseFamily` / `pickFamilyAttackSequence` / `pickFamilyReloadSequences`；按 `tf2_misc_dir.vpk` 实测序列补齐士兵霰弹装弹（`layer_reload_standing_secondary_arms*`）、工兵手枪/狙击手 SMG/间谍左轮/医生注射枪（`layer_reload_standing_arms_*`）、狙击手猎人弓（修正为 `item2`）与 Jarate（`item1`）、间谍电工器（`SAPPER_placeSapper`）、爆破手剑/工兵机械手/PDA 及水下装弹。

## v0.1.7 性能/缓存提速、鉴挂扩展、画质与设置/显示 UI 重设计（2026-12-16 全部完成）
- [x] **性能、内存与缓存管线升级**（`c89dc7f4`）：修复 `loadDemoPlaybackCache` 中 `ArchivedEntityStates` 别名持有整块 `rawVec` 导致的常驻内存泄漏；升级回放缓存至 **DPC6**（`EntityPropertyValue` 紧凑编码、跳过扫描期 `rawSoundMessages`、4 线程并行 `XPRESS_HUFF` 分块压缩/解压），实测 `pl_upward_f12.dem` 缓存写入从 2.90 s 降至 **1.35 s**（-53%），二次热加载从 1.05 s 降至 **0.61 s**（-42%）；`demo_header.cpp` 改用 Windows `CreateFileMappingW` 零拷贝内存映射扫描 + `checkpointStride=1024`，冷解析总耗时从 18.89 s 降至 **15.91 s**；加载后回收瞬态工作集页。
- [x] **鉴挂系统扩展（共 14 项引擎，DMA6 缓存）**（`4e82b54b`）：新增 **Anti-Backstab 反背刺**（1–2 tick ≥145° 瞬间转身并在 1–5 tick 内回正，标注 `LMAOBOX/Amalgam/Rijin`）与 **Spinbot 陀螺反自瞄**（连续 ≥12 tick ≥45°/tick 且累计 ≥720° 移动旋转，标注 `Cathook/LMAOBOX/Amalgam`），均接入 `AuditContextGuard` 白名单保护与 UI 异常列表标注。
- [x] **画质选项扩展 & 设置界面 UI 重设计**（`fb0986d2`）：开放全部 3 档画质预设（均衡性能 / 标准画质 / 低内存），渲染缩放扩展至 **50%–125%**，新增持久化且即时生效的 **模型细节 LOD（0/1/2/4）**、**3D 天空盒**、**水面渲染**、**地图实体光源**、**高精度弹道曲线** 选项与异常检测页 **急速开火 / Doubletap** 开关；设置界面重设计为深炭灰 + TF2 暖橙主题、圆角卡片容器、侧边栏高亮指示条与圆角胶囊开关。
- [x] **显示界面重设计 & 交互 UI 优化**（`8f7929ca`）：顶部工具栏「显示」菜单由系统白色弹出菜单彻底重构为自定义深色悬浮控制面板（`openWorkspaceDisplayPanel`），分组呈现「死亡后视角策略」分段按钮、「战斗与特效叠加」及「模型与场景快捷开关」圆角胶囊开关，支持连续切换不关闭且实时预览；为工作区顶部工具栏按钮（视角切换、透视、显示、地图、双窗格、设置）增加悬停高亮与边框反馈。

## v0.1.6 修复与升级（2026-12-16 全部完成）
- [x] **Upward POV Demoman 脚下黑盒子异物去除**（`e7ca1c9b`）：独立 prop 通道屏蔽所有 `CTFWearable*` / `CTFPowerupBottle` / `CTFSpellBook`，饰品 Bonemerge 通道丢弃 `mergedBones == 0` 的未绑定饰品，彻底杜绝脚下 `(0,0,0)` 原点异物。
- [x] **POV 非录制者第一人称模型/武器补全 + PVS 离开隐藏/重进恢复**（`e7ca1c9b`）：修复 `synthesizeViewModelForPlayer` 缺少 `hasModelIndex=true` 导致被动画合约拒收的问题，优先匹配 `idle` 序列；`g_povTargetLeftPvs` 触发时同步隐藏手臂/武器/挂件，重回视野立即恢复。
- [x] **Demoman 第三人称武器随动作移动（通用 `c_models` Bonemerge）**（`e7ca1c9b`）：将 `buildWearableBoneMatrices` 从仅限医疗枪/机枪/拳套扩展至所有全骨骼匹配的 3P `c_models` 武器（含榴弹发射器/粘弹发射器多骨骼），武器严格跟随 3P 射击/换弹/移动动画。
- [x] **击杀停留在原地，复活后视角回到原观察玩家**（`e7ca1c9b`）：`WorkspaceCameraPose` 记录死亡玩家实体与 tick，死亡停留期间暂停 `g_spectateDirector` 自动跳转，检测到原玩家复活后立即解除停留并切回原观察玩家（POV 录制者同步恢复录制视角）。
- [x] **Demo 紧凑磁盘缓存（二次打开秒加载 & 体积可控）**（`ee2536fc`）：开启 `kDemoDiskCacheEnabled=true`，升级至 `DPC5` 4MB 分块 `XPRESS_HUFF` 压缩（`pl_upward_f12.dem` 缓存从 624.22 MB 压至 139.54 MB，4.5x 压缩；二次打开实测 **1.05 s** 秒加载 vs 冷扫 18.89 s），内置 512 MB 目录 LRU 自动清理。
- [x] **鉴挂系统全面升级（参考 GitHub 开源反作弊与知名外挂特征，明确标注外挂类型）**（`589c370c`）：参考 MegaAntiCheat / Nocrex/demo-analysis / StAC-tf2 / Little-Anti-Cheat，新增 **Crit-Hack 暴击操纵挂** 与 **FakeLag/Backtrack 假卡回溯** 检测，并为全部外挂检测输出中英文明确外挂类型与 LMAOBOX/Amalgam/Cathook/Rijin 特征标签（分析缓存升级至 `DMA5`）。

# TF2 Native 总任务清单（2026-11-30 晚间审计修订版，唯一有效版本；2026-12-02 夜间再修订；2026-12-07 晚间再修订）

> **单源真相声明**：本文件（仓库内 `docs/reports/MASTER-TASKLIST.md`）是项目唯一有效的总任务清单。**立即废止**仓库外 `D:/TF2_Native_Delivery/handoff/MASTER-TASKLIST.md` 双写同步，避免旧快照反向覆盖主库（2026-11-30 `df2c7e5f` 已发生旧版覆盖事故）。
> **本次修订依据**：对 `elo6371/tf2-native-dev`（`task/merge-all` @ `df2c7e5f`、`wip/lt2-worldlights-20261130` @ `18fd53f5`）及近期合入提交（`63e51d80`、`426d4530`、`28ced450`）逐行审计，并对照 [ValveSoftware/source-sdk-2013](https://github.com/valvesoftware/source-sdk-2013)、[NPAR 2007](https://steamcdn-a.akamaihd.net/apps/valve/2007/NPAR07_IllustrativeRenderingInTeamFortress2.pdf)、[SIGGRAPH 2006](http://www.pixelmaven.com/jason/articles/SIGGRAPH06_Course_ShadingInValvesSourceEngine.pdf) 与 [demostf/parser](https://codeberg.org/demostf/parser) 核验后更新。

## 0. Claude Code CLI 执行协议（每次会话必读，优先于一切默认习惯）

本节直接面向 **Claude Code CLI（lead 及全部子智能体）**，用于约束编排方式、验证门槛与沟通风格：

### 0.1 启动自检（30 秒内完成）
1. 仅以本仓库 `docs/reports/MASTER-TASKLIST.md` 为真相，严禁从仓库外 `handoff/` 拷旧文件覆盖。
2. 动手前先执行 `git rev-parse --short HEAD`、`git status --short --untracked-files=no`、检查锁文件状态；发现文档与 `git log` 冲突时，**以 `git log` 实测提交为准并立即修正文档**，不准照抄过时任务板。

### 0.2 子智能体编排铁律
1. **只读任务全并行，写代码全隔离**：
   - 源码出处查找（`[S]` / `[DA]`）、diff 审查、日志归因、静态检查 → **单轮并行派发多个只读子智能体**，每个子智能体只返回 `file:line + 结论 + 证据`，严禁返回长篇散文污染主上下文。
   - 代码改动与编译验证 → 每个写入子智能体独占独立 worktree + 分支，按文件所有权切分；**F 是唯一合入人与唯一 `main.cpp` 落刀人**，严禁多代理并发改 `main.cpp`。
2. **三件套缺一不准合入（No Evidence, No Merge）**：
   - 任何新功能开关（尤其 `LT` 光照线）合入 `task/merge-all` 前，必须同时满足：**① OFF 态两族 pin `SAME`；② ON 态真实触发且像素/断言 `PASS`（禁止 `darkened=0` 或 `NOT RUN` 蒙混过关）；③ 变异测试必红**。
   - 缺任意一项一律留在 `wip/*` 分支，**lead 必须打回，严禁把未过 ON 态验收的代码合进 `task/merge-all`**。
3. **防幻觉与防发明常数**：
   - 任何渲染公式、物理常数、BSP lump、协议位宽必须附 `[S]`（官方 SDK / 本地 `tf2_src`）或 Valve 论文的精确 `file:line` / 公式。找不到出处必须标 `UNVERIFIED` 并停手询问，**严禁拍脑袋发明魔数**（反例：`LT-4` 中无出处的 `0.25 / 0.08 / 1.35`）。
4. **两败熔断**：同一编译错误、门禁失败或脚本异常连续 2 次未解决，立即停止盲目重试，输出根因假设并切换方案或上报。
5. **证据不放 `.scratch/`**：可复现门禁脚本和包装器一律进 `tools/` 或 `_shared/`，严禁留在 `.scratch/` 导致清理时丢失。

### 0.3 汇报与语言风格（务实、零废话、证据优先）
- **先结论，后证据，再拍板**：开篇 1 句给状态（`PASS / FAIL / BLOCKED`），紧跟紧凑数据表（命令、exit code、commit SHA、关键计数/SHA），末尾只列需要所有者拍板的 1–3 个具体选项。
- **禁客套与自夸**：不说“已完美完成”“非常顺利”“感谢您的反馈”，不复述过程流水账。
- **诚实标态**：没跑写 `NOT RUN`，没查到写 `UNVERIFIED`，静态分析无法确认的单独列 `待证项`，绝不把骨架或仅测默认关的代码写成“已落地”。

## 1. 当前实测状态（截至 2026-12-02 下午）

| 项 | 实测值 | 备注 / 纠偏 |
|---|---|---|
| 开发主库 | [elo6371/tf2-native-dev](https://www.google.com/search?q=https://github.com/elo6371/tf2-native-dev)（私有），分支 `task/merge-all` | 公开库 `tf2-demo-player-native` 保持 `DISABLED` 至 3A 完成 |
| 主分支 HEAD | `7fb8998e`（文档提交后见 git log） | 12-02 下午合入：G0-2a/b、G0-3、G0-4、D-28、D-29、D-26（运行层 + 产品接线，默认关）、DB-1（QAngles + 参考重生成 + lifecycle）、DB-4a（trace，默认关）、A11+B-1（默认关） |
| 未验证 WIP 分支 | `wip/lt2-worldlights-20261130` @ `18fd53f5`（历史快照） | LT-2 重做于 `task/lt2-r3`（基于 `681cdddd`）；修复未过三件套前仍禁止合入 |
| 工作树与磁盘 | 5 棵活跃分支树 + 主合并树 + 3 棵保留脏树；**D: 60 GB 可用（`df -BG D:/`）** | 已清 43 棵干净已关闭 worktree；构建目录约 250 MB/棵 |
| 唯一锁 | `bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh <owner> -- <cmd>` | 驱动层持锁，被调脚本统一带 `--unlocked` |
| 两族默认关 pin | `alpha`: `68fc0c59…`（`colors=29295`）；`beta`: `b4da48ee…`（`colors=26944`） | DB-1 QAngles 修复后按裁决 A 重钉（`8c8de695`），驱动与门禁同步 |
| **M0（D-95 & D84-7）** | **已全部收口（CLOSED）** | `D-95` (`b27ca295`, 20/20 零容差 PASS)、`D84-7` (`808327d6`)；**清除 `PROJECT-STATUS` 中过时的 11-29 冲突描述** |
| **v0.1 目标日期** | **2026-12-23～12-28** | 统一口径；`PROJECT-STATUS` §0 误写的 `2026-12-11` 作废 |

**代码优先参考仓库（分级，严禁复制 Valve 或 GPL 代码）**

| 分级 | 代号 | 仓库 | 用途与边界 |
|---|---|---|---|
| 本项目 | 开发库 | [elo6371/tf2-native-dev](https://www.google.com/search?q=https://github.com/elo6371/tf2-native-dev) | 私有主库（`task/merge-all`） |
| **一级权威** | `[S]` 官方 SDK | [ValveSoftware/source-sdk-2013](https://github.com/valvesoftware/source-sdk-2013) | 2025-02 官方 TF2 SDK；动画/BoneMerge/武器/视角/光照权威 |
| **一级权威** | `[S]` 本地树 | 本地 `D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src` | 2020-04-23 引擎+游戏源码快照；C 组审 diff 默认对照树 |
| **一级对拍** | `[DA]` | `wombo14/tf2-demo-analyser`（本地参照，公网未索引） | BSP 碰撞/hull trace/插值算法对拍；**GPL-3.0，只对算法、不抄代码** |
| 二级协议 | Parser | [demostf/parser (Codeberg)](https://codeberg.org/demostf/parser) / [allprops.txt](https://git.demos.tf/demostf/parser/src/commit/cf9cb4826712421f888574baf61e4eda6ce801d1/test_data/allprops.txt) | `.dem` 协议与 Netprop（`m_hObserverTarget`/`m_iObserverMode`/`m_iClass`/`m_flSimulationTime`）核对 |
| 三级对拍 | `[T3-DS]` | [programmer1o1/demoscope](https://github.com/programmer1o1)、[bryjch/dribble.tf](https://github.com/bryjch/dribble.tf) | 仅作第三方 3D/CSV 对拍，不当实现依据 |
| 明确排除 | — | `demostf/demo.js`、`Nocrex/tf2-demo-player` | 已归档或非渲染器 |


### 2026-12-02 下午合入与待决（相对 11-30 快照）

| 项 | 提交 | 证据/状态 |
|---|---|---|
| G0-2a capture / G0-2b diagnostics | `445fa28d`+`897864ad` / `9d482a06` | main.cpp 机械拆分；frame/quiet capture、摘要逐字节、两族 SAME |
| G0-3 hud_shell / G0-4 demo_session | `c62178e4` / `824d9aff` | HUD 轨迹一致；demo 打开/扫描/analysis；两族 SAME |
| D-28 文档收口 | `1f57958b`（`39faf0f4`） | `[S]` 证据确认无需改码 |
| D-29 双槽基线 | `3102449c`（`bf132f46`） | 包级 `updateBaseline`；POV 10,116 次更新；变异 25 FAIL、恢复 143 PASS |
| D-26 运行层 + 产品接线 + Checkpoint | `2c6952dd` / `a12a6c48`（`a5540165`）/ `33be80b9` | 三路径 bit-exact；`--tick-phase-pure` 默认关；**R-D26-SNAPSHOT-1 放宽后玩家激活 1→494/502**；`PHASE-SEEK-CHECK=PASS 36`；变异红 |
| DB-1 QAngles + 参考 + lifecycle + A1 | `eff2c2a1` / `25d67f81`+`5a155649` / `ef232c11` / `caa10d8b` | **CLOSED**：fixture 111/0；parity **439 配对、0 unpaired、PASS**；A1 无原点祖先单位变换；budget 重钉 PASS |
| DB-4a per-tick trace | `14fe6f6a`（`266fac6d`） | 546 行=21×26；位移 63.0、误差 0.0000；变异红 §3；§2 待 DB-4b |
| A11 + B-1 | `1bcd06f8`（`408bd446`） | `--foot-orientation` 默认关；OFF aimYaw=0、ON −32.419/＋74.648；变异 3/3 |
| A12 手势层 | `59a5e936` | 默认关；off 逐字节=alpha pin、ON `af148ca1…` 不同、off 无 gesture 行；selftest 80、`A12-GESTURE-LAYER=PASS` |
| A8 8 向混合 | 代理运行中 | — |

**待决**：DB-1 A 类契约（A1 参考回退 / A2 双侧不可解析）；DB-4b（渲染器绘制 + DB-3 S9b 冲突裁决）；`R-D26-SNAPSHOT-1`（Checkpoint 放宽）；A11/A12 默认翻转；`verify-release` 是否放行。

### 2026-12-02 17:48 覆盖裁决与后续合入

> 原始裁决存档 `docs/reports/OWNER-RULING-2026-12-02.md`；本节为任务清单侧的同步。

- **默认翻转提前（覆盖 11:54 的“等 M2”裁决）**：`g_cliFirstPerson`（第一人称武器）、`g_cliFootOrientation`（A11 脚部/aimYaw）、`g_cliGestureLayer`（A12 手势层）三项默认改为 `true`（`835e9582`）。验证：两族 pin 仍 SAME（族 argv 用 `--debug-camera`，不进第一人称通道）；A11 门禁 PASS；A12 门禁按新语义更新后 PASS（默认 `af148ca1`、显式 off `042e3d6e`、默认有 gesture 行而 off 为零）；默认轨迹有 `viewmodel: first-person on`，`--first-person off` 无。M2 其余默认（clean-matte 等）不受影响。
- **DB-4b 渲染器绘制**（`c5663c09`）：动态 brush 顶点缓冲 + 逐 tick 绘制，默认关；`DYNAMIC-BRUSH=PASS`（off `30988d52` / on `84a1fbdf`，位姿误差 0.0000，门移动 10,607 px，变异红）；S9b 收紧为只比静态类。
- **DB-3 `.text` 重钉**（`tools/db3-text-pin.txt`）：本批产品源码变化后为新 `50f8ad6a…`（原 `6bb88252…`）；`--pin-only --require-pin` PASS。
- **A8 8 向混合**：代理仍在队列中（长时间锁竞争），未合入。

### 2026-12-03 v0.1.0 发布候选（RC）

- **版本**：`0.1.0`（`versionCode=100`，`VERSION.txt` + `.identity` 随包；`--version` 实测 `sourceTree=107a6abd`）。
- **便携包**：`C:\Users\Administrator\Desktop\TF2-Demo-Player-Portable\` 与同名 `.zip`（1.9 MB）；含 exe、VERSION、README、RELEASE-NOTES、LICENSE、THIRD-PARTY-NOTICES、run.bat、identity。复制到包目录后冒烟运行 `rc=0` 并出帧。
- **本批新增合入**：UI S2b 深色主题（`107a6abd`，owner-draw 菜单/工具栏/状态栏，`UI-SHELL=PASS`，off pin SAME）；P4 玩法特效默认开（`7e19b2f2`）；D-21 step 28 Step A 诊断（`f58bc569`，默认关、Step 28 仍 SKIP）；文档治理（`e66ca3d0`）。
- **发布说明**：`docs/reports/V0.1.0-RELEASE-NOTES-2026-12-03.md`。
- **按所有者 14:03 裁决**：本批以**人眼实测**为验收；`verify-all`（43 步）/`verify-release`（21 步）全链仍延后，不作为本批闸门。
- **发布前剩余**：M2 clean-matte 默认确认（owner）、M3 基线目视（owner）、M4/M5 第二台 Windows（12-05 前）、M6/M7 v0.1.0 正式 Release（12-23~28）；D-21 step 13/28 具名 SKIP 与既有输入/仪器红（不阻断手动体验）。

### 2026-12-04 第三人称武器默认挂载与 pin 重钉

- **默认翻转**（`5201612c`）：`native/src/main.cpp` `playerWeaponAttachEnabled` `false` → `true`。owner 口径：第三人称玩家手上必须有（第三人称）武器，看不到是缺陷不是视角预期；`--player-weapon-attach off` 保留为 A/B 基线。
- **门禁口径**（`ccfb4a78`）：`class-pixels-check.sh`、A8/A11/A12、`tools/lt-clean-matte-gate.sh` 显式加 `--player-weapon-attach off`（这些 pin 的世界绘制基线是在无挂载语义下抓的，不能让新默认烤进基线）；`third-person-weapon-check.sh` 与 `class-pixels-check.sh` 另加 `--ui-shell off`（沿用 2026-12-03 家族 pin 口径，Win32 外壳 20px 客户区差异曾使 pin 误红）。
- **像素检查器修正**：`t83-weapon-pixels.py` 按产品实际的正 `biHeight` bottom-up 写盘翻转读行（`native_renderer_capture.cpp:379-382`）；未翻转时 demo 行 `centreShareFromTop` 从脚量起、手部枪被读成腰下枪（`0.832 FAIL`），翻转后 `0.211 PASS`。`synth_checker_test.py` 同步改为 bottom-up 写入并换算 Source 空间坐标。
- **重钉第 2 步补实现**：`propose-refresh.py` 在仓库中从未存在（2026-11-10 那次在临时目录运行、未提交），本次补 `tools/propose-class-pixel-refresh.py`，从 `entity-id.txt` receipt 重写 4 份 `provenance.json`，并在 receipt 记录的二进制与磁盘 exe 不一致时拒绝写入。

## 2. 本轮代码与文档审计揪出的阻断缺陷（P0 立即返工清单）

> **2026-11-30 22:30 状态**：本表全部 Phase 1 缺陷（`BUG-LT3-1/2/3`、`BUG-LT4-1/2`、`BUG-LT2-1/2`、`BUG-CH-1`）均已关闭并合入，见 §3；未验证残留见 §3 表下的「待证项」。

以下缺陷均经 2026-11-30 逐提交源码核对实锤，**在关闭这些缺陷前，禁止将 `LT` 工作线标记为完成，禁止推进 M2 翻默认**：

| 缺陷 ID | 涉及提交 / 文件 | 实锤问题（对照官方源码/论文） | 修复要求与验收标准 | 负责 |
|---|---|---|---|---|
| **BUG-LT3-1** | `63e51d80` `native_renderer_shaders.cpp:223,230-234,824,831,839-840` | **只取 `.r` 灰度丢弃 RGB 色彩**：`lightWarpLut.Sample(...).r` 把 TF2 标志性的 3 通道彩色光扭曲（如 `pyro_lightwarp.vtf` 暗部暖色/亮部冷色）阉割成了单色标量。 | 改为采样 `.rgb` 3 通道并乘入直接光颜色。 | E / D |
| **BUG-LT3-2** | 同上 | **漏乘 `2.0` 且误叠加平方**：对照 [NPAR 2007 §5.1](https://steamcdn-a.akamaihd.net/apps/valve/2007/NPAR07_IllustrativeRenderingInTeamFortress2.pdf)，启用 `$lightwarptexture` 时应为 $\gamma=1$（不平方）且查表输出必须 **`* 2.0`**（映射 $[0,1]\to[0,2]$，中灰 `0.5`=`1.0`）；仅无 lightwarp 时才用标准 Half-Lambert 平方 `(0.5*dot+0.5)^2`（[SIGGRAPH 2006 §8.4.4](http://www.pixelmaven.com/jason/articles/SIGGRAPH06_Course_ShadingInValvesSourceEngine.pdf)）。当前代码开启 LUT 后仍走 `halfLambert * halfLambert` 且无 `* 2.0`。 | 严格分支：开启 LUT → `2.0 * lightWarpLut.Sample(clampSampler, float2(hl, 0.5)).rgb`（不平方）；关闭 LUT → `(hl * hl)`。补 ON 态像素/背光对比断言 + 变异必红。 | E / D |
| **BUG-LT3-3** | 同上 | **复用 `sampler0` 存在 Wrap 越界风险**：1D LUT 若用 `WRAP` 采样器，`u=0` 与 `u=1` 边缘双线性滤波会互相串色产生亮斑。 | 绑定专用 `D3D11_TEXTURE_ADDRESS_CLAMP` 采样器给 `t13`。 | E |
| **BUG-LT4-1** | `426d4530` `native_renderer_shaders.cpp:627-637`、`native_renderer_frame.cpp:131-150` | **发明魔数，违背 Source 引擎语义**：硬编码 `lerp(..., 0.25)` + `if (max < 0.08) *= 1.35` 无任何 `[S]` 出处，硬阈值 `0.08` 会在暗区产生亮度断层；实测 5 个 tick `darkened=0` 从未触发。对照 [VDC Ambient light](https://developer.valvesoftware.com/wiki/Ambient_light)，`r_ambientboost` 应比较环境光与直接光占比（`r_ambientfraction=0.1`、`r_ambientmin=0.3`、`r_ambientfactor=5.0`）做连续平滑提亮，而非硬阈值阶跃；`r_lightaverage` 为跨帧时间平滑。 | 删除 `0.25/0.08/1.35` 魔数，改按 `[S]` 本地 `tf2_src` 的 `r_studiolight` / `ambientboost` 连续公式实现；补充真正处于暗区的测试 tick，确保 `darkened > 0` 且 ON 态像素断言 + 目视对比 PASS。 | E |
| **BUG-LT4-2** | `426d4530` `native_renderer.h:2421-2435` | **双开关死锁**：`ambientCubeArmEffective()` 写成 `ambientSmooth && ambientBoost && leafAmbientEffective()`，单独开启任一参数均无效。 | 解耦为独立开关判定，各写独立 ON/OFF 变异断言。 | E |
| **BUG-LT2-1** | `wip/lt2-worldlights-20261130` (`18fd53f5`) `bsp_map.h:735-736` | **漏读 HDR Lump 54**：`decodeWorldLights` 仅读 LDR lump 15（`LUMP_WORLDLIGHTS`），忽略 HDR lump 54（`LUMP_WORLDLIGHTS_HDR`），与文档声称“lump 15/54 解析”不符（[VDC BSP (Source)](https://developer.valvesoftware.com/wiki/Eo/BSP_(Source))）。 | 优先读 lump 15，若为空则回退读 lump 54（或按当前地图 LDR/HDR 模式选择），记录实际读取 lump 编号到 trace。 | E |
| **BUG-LT2-2** | `18fd53f5`（6 个 C++ 文件，**0 个 `.hlsl` 文件**） | **着色器未接入 `dworldlight_t` 类型与圆锥衰减**：`bsp_map.h:320-339` 解码了 `emittype_t`（`emit_surface/point/spotlight/skylight/quakelight/skyambient`）、`stopdot/stopdot2/exponent`，但无 `.hlsl` 改动，存在 Top-4 光源未接入像素着色器或聚光灯圆锥衰减缺失风险。 | 补齐 `.hlsl` 对 Top-4 光源（含 `emit_point` / `emit_spotlight` `stopdot`/`stopdot2` / `emit_skylight`）与 `1/(c + l*d + q*d^2)` 衰减计算；核查 `bsp_map.cpp`/`native_renderer_frame.cpp` 中 `r_worldlightmin=0.0002` 裁剪与 PVS/遮挡过滤；过全套 ON/OFF/变异门禁前**严禁合入**。 | E |
| **BUG-CH-1** | `28ced450` `chase_camera.h:21-35` | **追尾相机常数偏离官方 SDK**：代码写 `minDistance = 32.0f`、`hullHalf = 16.0f`；官方 [c_baseplayer.h](https://github.com/pmrowla/hl2sdk-csgo/blob/master/game/client/c_baseplayer.h) / [c_baseplayer.cpp](https://github.com/pmrowla/hl2sdk-csgo/blob/master/game/client/c_baseplayer.cpp) 为 `minDistance = 16.0f`、`WALL_OFFSET = 6.0f`（`±6` hull）。`±16` 过宽会在窄通道提前撞墙拉近相机。 | 与本地 `[S]` `c_baseplayer.cpp` 核对后修正为 `minDistance=16.0f`、`hullHalf=6.0f`；同步在 `R1-d` 收尾中核对蹲姿 `VEC_DUCK_VIEW` 与 TF2 死亡/碎尸回退（[c_tf_player.cpp](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/game/client/tf/c_tf_player.cpp)）。 | A |
| **BUG-DOC-1** | `PROJECT-STATUS-2026-11-30.md` & `MASTER-TASKLIST.md` (`df2c7e5f`) | **四处严重文档自相矛盾**：① `MASTER-TASKLIST.md` 被 11-29 旧版覆盖；② `PROJECT-STATUS` §5/§7 仍写 D-95 1-LSB 未定位、D-95-P2/REPIN/D84-6 pending，与 §3 `b27ca295` 及 `808327d6` 矛盾；③ v0.1 目标日期写成作废的 `12-11`；④ `.scratch/a1d` 误删 61 个 l14/LT-1 未跟踪运行脚本。 | 用本清单覆盖 `docs/reports/MASTER-TASKLIST.md` 并同步更正 `PROJECT-STATUS-2026-11-30.md`；废止仓库外 `handoff/` 双写；重建 l14 包装脚本并纳入 `tools/` 跟踪。 | lead / F |

> **静态分析无法确定（待本地核实）**：
> 1. `wip/lt2-worldlights-20261130`（`18fd53f5`）中 `bsp_map.cpp`、`native_renderer_frame.cpp`、`main.cpp`、`main_cli.h` 四个文件的完整 diff 行号、Top-4 排序公式及是否做 PVS/cluster 裁剪；
> 2. `28ced450` 中 `main.cpp` 三处 `setObserverDemoViewWorld` 挂接细节与 `viewEntity`/`m_iClass` trace 观测字段是否已完整落地。

## 3. 已闭环里程碑与已落地项（从活跃队列移除）

| 类别 | ID / 项 | 提交 SHA | 验证状态 |
|---|---|---|---|
| **M0 收口** | **D-95**（Bug S 墙钟切片 + Bug J `deviceFlags=0x8`） | `b27ca295` | **CLOSED**：空载 10/10 + 负载 10/10 零容差 PASS；两族 pin `SAME`，REPIN 取消 |
| **M0 收口** | **D-84**（tick 纯度 + D84-6 替代读数 14/14）+ **D84-7** | `12efdb5e` / `808327d6` | **CLOSED**：M0 完成，磁盘清理至 103.6 GB |
| 光照线 | **LT-1**（`--lighting-preset clean-matte`，哑光关高光/阴影/HDR） | `70c63ef5` + `d1fbc2aa` | **CLOSED**：5 项全绿（N1 SAME、N2 六像素 PASS、N3 ON 9/9、C/D 13/13、终版复跑 PASS） |
| 协议/解码 | `CA-06 / CA-07`（`SPROP_NORMAL`）、`CA-01`、`CA-02a`、`CA-02b` | `636c3d47` / `84162234` / `82c0d390` / `6961d662` | 代码已合（`CA-02b` 待关任务单） |
| 动画/视角 | `CA-04+N18`、`CA-05+FP-6`、`CA-09`、`DB-2`、`DB-3 S2`、`R1-b/c+WA-1+DB-1` 九合一 | `a7634b7e` / `a3069cc9`+`aca53da0` / `164ed156` / `306dffb7` / `806b1e6c` / `4d9e1dae` | 代码已合（收尾门禁账目见 §5） |
| 光照线 | **LT-3**（`BUG-LT3-1/2/3`：RGB lightwarp + `2.0` 不平方 + 专用 CLAMP 采样器 s3） | `681cdddd` | **CLOSED**：构建 0/0、`--mode lt3` PASS（OFF `cb21645a…` / ON `6c70a14d…`）、两族 pin SAME、变异 B 门禁红 |
| 光照线 | **LT-4**（`BUG-LT4-1/2`：删 `0.25/0.08/1.35`；VDC 连续 boost + 真 `r_lightaverage` 固定 dt 平滑；双开关解耦为 mask 位） | `a05937ed` | **CLOSED**：`--mode lt4 --tick 30000 --smooth-tick 64161` PASS（boost `arm=2 boosted=48`、smooth `arm=1`）、变异红、两族 pin SAME |
| 光照线 | **LT-2**（`BUG-LT2-1/2`：lump 15/54 回退 + `.hlsl` Top-4 光源类型/衰减 + `--worldlights-bsp`） | `47e2a589` | **CLOSED**：构建 0/0、`--mode lt2` PASS（OFF `cb21645a…` / ON `5d7f7444…`）、两族 pin SAME、变异 `cap 4→0` 门禁红；HDR lump 54 与 PVS 见下方待证项 |
| 相机 | **chase**（`BUG-CH-1`：16/96/6/48 + hull trace 接入 + `applyDiagnosticView` 收敛 + `class=` trace） | `b1f87218` | **CLOSED**：构建 0/0、l14 四跑 PASS（`applied=501`、`hard_cap=0`、`recovery_fast=0`、`class/traced=501`）、调试优先级 `applied_chase=0`、两族 pin SAME |
| 尾项 | **R1-b / R1-c**（碰撞射线 parity + HLTV 相机） | `1d8f2399`（合并 `f5258474`） | **CLOSED**：`R1B-RAY-PARITY=PASS rays=1000`；`hltv_camera_probe 1101/1101`（floor 176）、`d48 73/73`（floor 70） |
| 尾项 | **WA-1**（第三人称武器挂接拒绝账目） | `1d8f2399`（合并 `f5258474`） | **CLOSED**：`held=16 noDraw=1 inactive=0 slotMissing=0`，pin 已落；合并树复跑复现 |
| 尾项 | **CA-02b**（单点插值视图） | `1d8f2399`（合并 `f5258474`） | **CLOSED**：`series=4165 dormant=1305`、red-late 真红；顺带修 dormancy 重臂 bug；合并树复跑复现 |
| 光照线 | **CA-03**（世界光图 Gamma×OVERBRIGHT 2.0，默认关；`--world-lightmap-encode linear\|gamma`） | `5845d4b5` | **CLOSED**：`--mode ca03` PASS（OFF `cb21645a…` 重复一致 / ON gamma `ee107c09…`）、两族 pin SAME（合并树复跑同 SHA）；变异 decode-always-on → alpha/beta `CHANGED`、`REPIN-TWO-FAMILIES=FAIL`；`present()` 单色误判同轮修复（见 §3 #7） |
| 治理 | **D-22**（门禁设置隔离 + 显式/绝对 exe） | `0b1970c3` + `ef5ad2a3` | **CLOSED**：7 个脚本改用隔离 settings；`entity-material-check` 绝对路径修复后 `ENTITY-MATERIAL=PASS`；真实 `%LOCALAPPDATA%` 配置 SHA/mtime 未变（`LIVE_SAME=yes`） |
| 世界材质 | **step 29 material-coverage**（control 改 `--texture-budget-mib` + N07/ff79365b 归因重钉 + `windingFacesViewer` 符号修复） | `722c59c4` + `4526902d` | **CLOSED**：`MATERIAL-COVERAGE=PASS`；include face-trace 28/28、distinct=1；control `83/58/2`；两族 pin SAME |
| 动画 | **CA-02c**（单点插值：P0 行读取器对等 + fractional tick + bracket API + 写回；默认关） | `42192c7f` | **CLOSED**：OFF 两族 SAME；ON 可见玩家帧 `b7bb34e8…` ≠ OFF `60ad1620…`（1277 `src=lerp`）；变异 M1 `52f566c3…` 偏离正确 ON 基线；库侧探针 54/146、CA-02b 门禁 PASS |
| 工具治理 | **失效工具退役**（`tools/lt4-ambient-*` 墓碑化；`spectate` m1/m6 变异修复） | `943a83ad` | **CLOSED**：两臂 `MUTATION-RED`，基线 `SPECTATE-CHECK=PASS`，`native/` 零改动；留下的只是注释型行号 pin（不阻断） |
| 刷模型/账目 | **DB-3 收尾**（恢复历史基线 + `brush-entity-check` 重指向 + `.text` 重钉） | `edff967f` | **CLOSED**：基线 45 文件/105.3 MiB 哈希全匹配并入库；`BRUSH-ENTITY=PASS sections=10`；四臂零漂移；S10 4/4 变异红；`.text` `78919a44…→6bb88252…`（归因 32 提交）；DB-4 v0.2 |
| 重构 | **G0-2a `capture_export`**（capture 武装/读数/退出搬出 `wWinMain`；`quiet-capture` m3 与探针修复） | `445fa28d` + `897864ad` | **CLOSED**：构建 0；`FRAME-CAPTURE=PASS` + 变异 2/2；`QUIET-CAPTURE=PASS`；m3 三红；两族 SAME；warn/identity/audit PASS；`quality-audit` 缺 07-02 录像、`--device` 臂环境依赖（均既有） |
| 重构 | **G0-2b `diagnostics`**（退出摘要 + 眼统计搬出 `wWinMain`） | `9d482a06` | **CLOSED**：构建 0；两个 exe 两族 pin SAME；45 行摘要逐字节一致（掩码实时 `prog/focus`；alpha 未掩码也一致）；同 exe 双跑对照；warn PASS |
| 重构 | **G0-3 `hud_shell`**（每帧 HUD/相机块搬出 `wWinMain`） | `c62178e4` | **CLOSED**：构建 0；两个 exe 两族 pin SAME；warn PASS；HUD 轨迹确定性行一致，差异仅为变化打印行且同 exe 双跑也复现 |
| 重构 | **G0-4 `demo_session`**（demo 打开/扫描/analysis 搬出 `wWinMain`；纯引用式 DemoSession） | `824d9aff` | **CLOSED**：构建 0；两族 pin SAME；warn PASS；启动门禁 2 红与 demo-clock A5 为既有（G0-3 对照复现），变异全抓 |
| 资源/UI | **兵种图标路径修复（`task/class-icons`）**（`map_overview.cpp` `resolveClassIcon` 替换为 `[S]` 与 VPK/HUD 实存路径 `class_portraits` / `leaderboard_class_<short>` / `class_icon_orange_<short>`；收紧 `map-overview-check`/`timeline-hud-check` 断言；裁决见 `CLASS-ICONS-MERGE-AND-TIMELINE-SAMPLE-FIX-2026-12-02.md`） | `f3dc4190`（合并 `9e7857cb`） | **CLOSED**：`BUILD_RC=0`；`WARN-GATE=PASS new=0`；`GATE-LINT=PASS`；两族 pin SAME；`MAP-OVERVIEW=PASS (233 checks)`（`classIcons=12 chips=0`）；社区 HUD 松散 VTF 覆盖 `classIcons=12 chips=0`；`vgui/hud/` 变异 `MAP-OVERVIEW=FAIL` |
| 门禁 | **`timeline-hud-check` uber 采样框偏移修复（`task/timeline-sample-fix`）**（独立分支修复 `:1192` `usample track` 越界：`1192 292 55 3` → `1201 292 46 3`，对齐 `broadcast_hud.cpp:466-480` 与 `chargeSec<=5.5` 上界；裁决见 `CLASS-ICONS-MERGE-AND-TIMELINE-SAMPLE-FIX-2026-12-02.md`） | `70b7346e`（合并 `b253cd9d`） | **CLOSED**：`GATE-LINT=PASS`；合入后 `TIMELINE-HUD=PASS`（12/12 全绿，`track rect.white=0`、`chips=12 chipFallbacks=0`） |
| 文档收口 | **D-28**（string-table 历史/动态基线登记；`[S]` `engine/networkstringtable.cpp:640/695-705/726` 确认 `walkStringTablePayload` 对 precache/userinfo 同路径压空串，无需改代码） | —（docs-only） | **CLOSED（文档收口，2026-12-02 11:39 所有者裁决）**：见 `V02-BUFFER-RECLAIM-2026-12-02.md` §3 与收口文档 `docs/reports/D-28-CLOSEOUT-2026-12-02.md`；无代码改动、无门禁 |
| 尾项 | **DB-1**（父级变换 parity） | `caa10d8b` / 2026-12-16 回归修复 | **CLOSED（实测复验 PASS）**：分离纯 `CalcAbsolutePosition` 变换解算（`enforceRenderVisibility=false`，默认）与 T6.4/T6.7 渲染可见性拦截（`enforceRenderVisibility=true`），消除 T6.4/T6.7 引入的 38 条 `EF_NODRAW` 父节点与 1 条无原点祖先回归；`db1-parent-parity-check.sh` 实跑 `DB1-PARENT-PARITY-CHECK=PASS ticks=11871,39704,79235 paired=439 over=0 unpaired=0 max_delta=0.180228`，`entity_interp_view_probe --self-test` `157 assertions OK` |
| 尾项 | **DB-1 2026-12-02 复盘** | — | **所有者裁决拉回 v0.1 活跃范围**（见 `V02-BUFFER-RECLAIM-2026-12-02.md`）：真实影响已核实——Payload地图（`pl_`）弯道轨道上车厢挂载物位置/朝向错误（`[S] trains.h:58` `CFuncTrackTrain`为 Payload 推车基类）；重新排入就绪队列，仍须先查 `[S]` 定位真实根因再修 |
| 尾项 | **DB-4**（动态 brush 门禁） | — | **BLOCKED**：产品只发 `gpu: world brush dynamic model=`，无 per-tick `brush: dyn` pose 行 |
| 尾项 | **DB-4 2026-12-02 复盘** | — | **所有者裁决拉回 v0.1 活跃范围**（见 `V02-BUFFER-RECLAIM-2026-12-02.md`）：真实影响已核实——任何含会动的门/电梯/吊桥的地图（如 `pl_upward` 电梯）回放时固定在固定姿势，不跟随 demo 实际开关/移动状态（`main.cpp:11650-11696` 实测确认产品现在只发静态摘要行）；排入就绪队列，实现 per-tick `brush: dyn` trace 行 |

> **未验证 / 待证项（UNVERIFIED，不得当作已通过）**：
> 1. `LT-2` 的 HDR `LUMP_WORLDLIGHTS_HDR(54)` 回退是**静态实现**，尚无真实 HDR-only 地图实测（`UNVERIFIED`）。
> 2. `LT-2` 的 PVS 输入接口已接，但当前 `bspVisibleClusters` 为空、trace 为 `pvs=none`（未接 per-frame camera cluster）。
> 3. `LT-2` 原始 Source 强度在上传时 clamp 到 2.0，近灯可能过曝，待首次目视确认或归一化。
> 4. `LT-4` 的 boost 像素差异必须在 `--tick 30000` 证明（默认 pin 64161 上 boost trace 触发但像素惰性）；smooth 需 `--smooth-tick` 指定跨 visleaf tick。
> 5. `LT-4` 的旧 `tools/lt4-ambient-gate.sh` / `lt4-ambient-capture.sh` 仍引用已删除的 `0.25/0.08/1.35` 与旧 `arm=0/1`，**已失效，待退役或移植**。
> 6. `chase` l14 的 view-height（14/45/72）项 `NOT RUN`：c_baseplayer chase 路径不输出 `vh=`/`h=` 字段。
> 7. `D-21` step 28 **REOPENED（2026-12-01 11:47 所有者裁决）**：原 NOT-VIABLE 结论保留为历史，现按 Step A 只读诊断重开。新增默认关、零开销的 `BspSkippedTriangle`（仅 `collectSkippedForAudit == true` 填充），在 cp_sultry 上把 341 个 `unexplained` 像素分四桶：`skipped-brush` / `nodraw|hint-skip` / `prop_static` / `true_bsp_void`。`true_bsp_void > 0` → 真几何修复（必须 `[S]` 出处）；`== 0` → 才谈契约改写，且必须所有者目视（`【待目视】` 编号问答）。OFF 逐字节不变是硬门槛。裁决文件：`docs/reports/D-21-STEP28-REOPEN-RULING-2026-12-01.md`；`world-sky-gate` 17/17 PASS。**Step A 首轮实测（2026-12-01，`task/d21-step28` @ `59e0beff`）**：`world_hole_classify_probe` 构建 rc=0；cp_sultry 分类 **664 个 skipped-brush 三角形 / 318 面**（`func_door` 68/136、`func_respawnroom` 36/72、`trigger_*`、`func_nobuild/nogrenades/regenerate` 等），**nodraw=0、hint-skip=0**；`contents` 标 UNVERIFIED；`prop_static` / `true_bsp_void` **仍待两幅 id 图**（skipped-face id + prop id）归属，E-STEP28B 正在实现，`main.cpp` 补丁由 F 落刀。**Step A 结论（2026-12-01，裁决 `D-21-STEP28-PRESENT-BUG-FIX-APPROVED`）**：341/341 像素实为**已绘制的世界几何**——`--world-flat` 在这些点输出 `(178,255,194)=2×(89,158,97)` 或 `3×=白`，而 `world-geometry-hole-account.py` 的 `present()` 只认 1×，误判为 `missing`。已修 `present()`/`sky_mask` 接受 `clamp(k*C)`（`k=1..8`；**只改 account，不改产品/Step 28 契约**）。回归：坏 tick `341→0`；已提交 pl_odyssey 矩阵逐项不变（`missing=95892 / split 91258,4634,3`）；合成 20×20 clear 空洞仍报 `unexplained=400`。id 图归因重跑：`unexplained=0`、四桶全 0。**step 28 仍保持 SKIP**（pl_odyssey 地图 pin 未改），但 cp_sultry 场景已无空洞。
>    **2026-12-01 11:47 所有者复议：REOPENED，批准做 Step A 只读诊断**（见 `D-21-STEP28-REOPEN-RULING-2026-12-01.md`），不再视为已关闭结论；Step A 完成前仍保持 SKIP。
> 8. `D-21` step 29 的 world 半场仍红（control budget override 失效、`+252` 三角漂移、include face-trace 0/0），与换 demo 无关，需独立归因；weapon 半场选行已修（pin 仍 0/0/≥2）。
> 9. `D-21` 完整 `verify-all` 30 步与 `verify-release` 仍未跑绿；本轮只跑了个体门禁。
> 10. 语料收敛（`21d323c6`）：manifest 24→4、census/oracle/source-tv 三步锁内 PASS。**POV ground-truth 变异臂曾因 4 份全为 SourceTV 而 BLOCKED；已由 `b843ee87`（POV5，第 5 份 cp_sultry POV）恢复**——语料现为 4 份 SourceTV + 1 份 POV，POV 半场负控在位（slot-freshness POV 24 断言；census/oracle/source-tv 三步含变异 PASS），不再需要所有者就「是否引入 POV」做决定。step 15 覆盖范围按裁决从 9 份/955,845 包缩到 4 份/323,269 包；POV5 是否扩到 5 份由 step 15 自身输入决定。

## 4. 硬规则与 Clean-Matte 光照目标契约

### 4.1 工程硬规则（优先于一切时间表）
1. **先找参照再写计划**：每条计划附 `[S]` 或 `[DA]` 的 `file:line`；无出处 C 组直接拒审，不复制 Valve / GPL 代码。
2. **先审代码再验证，三件套全绿再合入**：OFF 态两族 pin `SAME` + ON 态实测触发 PASS + 变异必红。
3. **单锁与路径规范**：唯一 `lockrun.sh`（驱动层持锁，子脚本 `--unlocked`）；门禁脚本绝对路径（D-60）；传给产品的 env 路径先 `cygpath -m`（D-61）；门禁进锁前过 `bash -n` + `gate-lint.sh` + `--self-test`。
4. **F 是唯一合入人与唯一 `main.cpp` 落刀人**；新 CLI 开关走 `wWinMain` 前预消费区 + `continue`（防 C1061）。
5. **零容差与防呆**：每臂必带 `--window-size 1280x720` + `--quality`（禁 Performance 档），抓帧守卫 fail-closed（`colors=1` 判 INVALID），`/W4` 零新警告，带新源文件构建前必 `git add`（D-90）。

### 4.2 目标视觉与光照契约（Clean-Matte 竞技干净档）
- **世界受光**：静态 BSP Lightmap（`CA-03` Gamma 0..4 编码 × OVERBRIGHT 2.0 消暗部色带）+ `mat_hdr_level 0`、`mat_colorcorrection 0`（LDR 直出）。
- **人物/武器直接光**：`r_worldlights 4`、`r_worldlightmin 0.0002`（`LT-2`，支持 lump 15/54 + 聚光灯/点光/天光衰减）+ Half-Lambert $\gamma=1$ 查 1D **RGB** `$lightwarptexture` 并 **`* 2.0`**（`LT-3`，CLAMP 采样；注：按 [Source-1-Games #2823](https://github.com/ValveSoftware/Source-1-Games/issues/2823)，原版 `mat_disable_lightwarp` 仅影响 `LightmappedGeneric`，本器以 `--model-lightwarp` 独立控制）。
- **人物环境光**：6 面 Ambient Cube + `r_ambientboost 1`（按 `r_ambientfraction`/`r_ambientmin`/`r_ambientfactor` 连续提亮）+ `r_lightaverage 1` 跨帧平滑（`LT-4`）。
- **明确关闭项（`LT-1` 已闭环）**：`r_dynamic 0`、`r_maxdlights 0`、`mat_bumpmap 0`、`mat_specular 0`、`mat_phong 0`、`r_rimlight 0`、`r_shadows 0`、`r_shadowrendertotexture 0`。

## 5. 剩余任务执行顺序（按优先级严格串行排期）

### Phase 1（P0 立即执行：还清审计技术债 + 清零文档矛盾）
1. **同步文档与回收脚本（lead / F）**：用本清单覆盖 `docs/reports/MASTER-TASKLIST.md`，同步修正 `PROJECT-STATUS-2026-11-30.md` 四处矛盾；按 `L14-NEXT.md` 重建 `l14` 包装脚本并纳入 `tools/` 跟踪。
2. **返工 `LT-3` 与 `LT-4`（已完成并合入：`681cdddd` / `a05937ed`）**：
   - 修 `BUG-LT3-1/2/3`（`.rgb` + `* 2.0` + 去平方 + CLAMP 采样器），补 ON 态像素/背光验收与变异必红；
   - 修 `BUG-LT4-1/2`（删 `0.25/0.08/1.35` 魔数，改按 `[S]` 连续 `ambientboost` 公式 + 解耦双开关），换暗区 tick 验证 `darkened > 0` 与 ON 态像素/目视 PASS。
3. **补全并验证 `LT-2`（已完成并合入：`47e2a589`）**：在 `wip/lt2-worldlights-20261130` 独立树修 `BUG-LT2-1`（补 lump 54 回退）与 `BUG-LT2-2`（补 `.hlsl` Top-4 光源类型与衰减），核查 `r_worldlightmin=0.0002` 与 PVS/遮挡裁剪；三件套全绿后再提请 F 合入。
4. **修 `chase` 参数与 `R1-d` 收尾（已完成并合入：`b1f87218`）**：修正 `BUG-CH-1`（`minDistance=16`、`hullHalf=6`），收敛 `R1-d`（`task-23`）三处 `setObserverDemoViewWorld` 挂接并确认 `viewEntity`/`m_iClass` trace 观测齐全，重跑 `l14` 全绿。

### Phase 2（P1 核心阻塞：打通 D-21 整链与账目收尾）
5. **攻克 `D-21` 整链门禁（F / C）（进行中：step 26 已证非回归 PASS；step 14 已按 cp_sultry entity 2 重钉并锁内 PASS 24 断言 + m11 抓住；step 28 已按 2026-12-01 裁决 REOPENED 并完成 Step A：根因是 `present()` 单色误判（flat 2×/3× 已绘制），已修 account 并回归三项；step 29 weapon 选行已修、world 半场独立红；语料已按所有者裁决收敛为 4 份核心并三步 PASS `21d323c6`）**：现阶段最大系统风险（11-22 曾 `VERIFY=FAIL`：29 条缺输入/门禁过期 + 第 26 步 entity pass 30.5% 真回归）。利用现有 60 GB 磁盘，先补齐缺失输入、修复过期门禁，定位并解决 entity pass 30.5% 回归，拿下首次 `VERIFY-RELEASE=PASS 14/14`。

**2026-12-01 全链实测（`verify-all` 30 步，214 分钟）**：`VERIFY=FAIL (30 steps, 1 skipped)`；**18 步 PASS、11 步红、1 步 SKIP**。三类归因：
- **缺输入**：step 13（observer-focus 仍指向丢失的 POV 录音，未迁移到 cp_sultry；`camera-to-target=0`）；step 28（几何半场 SKIP，pl_odyssey 缺失；`WORLD-SKY-GATE` 17/17 PASS）。
- **脚本/门禁过期**：step 3（fixture pin 58→100）；step 10（Python Popen 用相对 EXE → WinError 2，同 `entity-material` 的 D-60 bug）；step 19（诊断计数器把容量 2048 报成 1831 扫描）；step 23–26（门禁自报 PASS，但断言数 pin 158/141/313/33 过期）；step 29（control budget `141/0` vs `64/77`，world 半场 `materials 144/112`、`batches 3/2`、`beyond-ceiling 80/48`、`bumpmap 57/50`、`input triangles +252`）。
- **真实产品回归（待查）**：step 27（SourceTV 死亡交接退化为瞬间切换：`intermediate=1`（期望 ≥5）、`largest step share=1.000`（期望 ≤0.30）、暂停期完成的交接=0（期望 ≥1））；step 8 m14（`resident eviction=3`、`attach exits=235`，期望 0）。
- 已过 18 步含 step 1/2/4–7/9/11/12/14–18/20–22/30；step 14 重钉、step 15 4 份、step 20 entity-material 均 PASS。

**2026-12-01 针对性修复（所有者要求：不再重跑整链，只跑红项）**。已合入：`51952516`（CA-02c 核心）、`b843ee87`（POV5 第 5 份）、`0e166807`（CHAINFIX：step 3 pin 100 / step 10 绝对路径 / step 23–26 计数 / step 27 交接墙钟）、`722c59c4`（Step29 control 改 CLI + 归因重钉）、`9cfb44b9`（step 27 进度占比度量，`SPECTATE-CHECK=PASS`；瞬间切/单帧跳负控仍红）、`769e8203`（step 13 改为具名 `NOT-OBSERVED`，变异 3/3 仍红）。逐项锁内验证：step 3 fixture=100、step 8 model `noDraw=3 slotRead=7`、step 10 oracle `compared=40 GATE=PASS`、step 23–26 门禁自报 158/141/313/33、step 27 PASS、step 13 NOT-OBSERVED（计具名 SKIP）。**红项已清**：step 19 的 POV fallback sweep 改为营名 `NOT-OBSERVED`（`45d33044`；bagel 仍冷=0，变异经 fixture 抓住）；step 29 的 include face-trace 根因是 `windingFacesViewer` 平面符号写反（`ff79365b` 引入，仅诊断 CPU、GPU 不受影响），修复后 **28/28 点、distinct=1、`MATERIAL-COVERAGE=PASS`**（`4526902d`；两族 pin SAME）；step 28 保持 SKIP。**后续留意**：hole-trace 的 `drawn=` 也调用同一 winder，消费它的门禁（如 map-geometry-lighting）应在下一次运行时复核。
6. **清账已合入的尾项（A / B / E）（进行中：`R1-b/c`、`WA-1`、`CA-02b` 门禁已 PASS，待 C 审合入；`DB-1` 暴露产品缺口保持红；`DB-4` blocked）**：完成 `R1-b/c`、`WA-1`、`DB-1`、`CA-02b` 任务单关闭，以及 `DB-3 → DB-4` 账目配平与门禁重生成。**DB-3 已 CLOSED（`edff967f`）**：历史基线从 salvage 包恢复，45 文件/105.3 MiB 哈希全匹配并入库；门禁路径改为 in-repo；S1/S2/S9/S10 全绿（`BRUSH-ENTITY=PASS scope=full sections=10`），四臂账目零漂移，off==on 帧与基线一致；仅 `.text` pin `78919a44… → 6bb88252…`（归因 32 个提交，含本会话 `42192c7f`/`4526902d`）。DB-4 按 15:19 裁决保持 v0.2。

### Phase 3（P1 功能补齐与架构解耦）

> **2026-12-02 11:54 所有者裁决：优先级插队。** 下述五项（动画细节线，2026-12-02 从 v0.2 拉回）在本轮就绪队列里排在最前面，先于 Phase 3 其余项（包括 `G0-5+`/`main_cli`/`playback_loop`/`scene_frame` 设计文档）。四项已批准可立即开工，一项（D-29）批准实现：
> 1. **DB-1**（父级旋转 parity）——影响 Payload 弯道挂载物位置/朝向。**根因已实证（`docs/reports/DB-1-ROOT-CAUSE-2026-12-02.md`）：`demo_header_net.cpp` 的 Vector/VectorXY 未传播 QAngles 的 low/high，`m_angRotation` 是原始 13 位整数（4096 应为 180.021975°）；组合顺序与挂点本身正确。** 另有门禁契约缺陷（无父实体行）与重放/CBeam 独立阻塞。 **已合入（`eff2c2a1`）：** 范围传播修复 + fixture 111/0 + 角度读数正确；两族 pin 经裁决重钉（`8c8de695`：alpha `68fc0c59…` colors 29295，beta `b4da48ee…` colors 26944），修复后 exe `REPIN-TWO-FAMILIES=PASS`。**2026-12-02 18:58 所有者汇报：DB-1 CLOSED**——parity 重跑 `439/0 PASS`（按 A1 裁决：无origin祖先按单位变换，子实体用自己local origin）。DB-3 的 `.text` pin 已归因重钉完成：`50f8ad6a…`，`--pin-only --require-pin PASS`；**2026-12-02 19:34 因 A8/A12 等后续合入再次改变 exe，最终重钉 `43f83c08…`，`--pin-only --require-pin PASS`**。
> 2. **DB-4**（动态 brush per-tick pose）——影响会动的门/电梯/吊桥（如 `pl_upward` 电梯）。**方案已出（`docs/reports/DB-4-PLAN-2026-12-02.md`）：必须拆 4a（F：per-tick trace）与 4b（渲染器绘制）；只做 4a 不能关闭 DB-4（on/off 帧仍相同），且 4b 与 DB-3 S9b 的 off==on 断言冲突，需裁决。** **DB-4a 已合入（`14fe6f6a`）：** per-tick `brush: dyn` 行（`--world-dynamic-brush` 默认关），绑定 `m_nModelIndex→modelprecache "*N"`、位姿来自 `m_vecOrigin/m_angRotation`+父链；off/default 逐字节一致；546 行=21×26；`ent=483` 移动 63 单位、product−probe=0.0000；变异红 §3；门禁 `^` 锚点与 playback/server tick 分歧修复。**2026-12-02 18:58 所有者汇报：DB-4b 已合入并推送（`c5663c09`）——渲染器绘制 + S9b 收紧（断言改为只比对静态类实体，排除动态brush）。`DYNAMIC-BRUSH=PASS`，门移动 10,607 px，变异红。§2（on 帧变化）现已正确变化，DB-4 CLOSED。**
> 3. **D-28**——纯文档收口（已确认不用改代码，归档即可）。
> 4. **D-29**——批准实现（见 `D-29-IMPLEMENTATION-APPROVED-2026-12-02.md`）：实现 per-entity 双槽基线缓存，强调先查 `[S]` 协议源码定位 `updateBaseline` 位触发时机的精确语义。**已完成并合入（`3102449c`）**：[S] 证实 `updateBaseline` 是包级位（`common/netmessages.cpp:1657/1687`），客户端两槽复制/Enter 合并；实现双槽 + gap 回退。证据：5 份语料 `entityHistoryHasGap` 0/5（STV 从不置位；POV 10,116 次更新、163,735 次槽匹配 Enter）；强制 gap 扫描从 Gap 32/32 → 1 checkpoint/31 unavailable；解码报告字节一致；两族 SAME；变异 25 FAIL、恢复 143 PASS。
> 5. **D-26**（范围=全部，玩家+实体动画一起做）——见 `D-26-SEMANTICS-APPROVED-SCOPE-ALL-2026-12-02.md`：`phaseForTick()` 纯函数相位计算套用到所有 skinned 实体，工作量需按扩大范围重新估。**运行层增量已合入（`2c6952dd`）：`animation_phase_for_tick` + `phase_seek_probe` + `phase-seek-check`，`PHASE-SEEK-CHECK=PASS`、变异红、两族 SAME；玩家与非玩家（CDynamicProp）三路径同 tick bit-exact。`main.cpp` 接线未做（F-only），剩余 7 项：回退 seek 清理 `:15501`、`advanceAnimationClock` 替换 `:16610`、非玩家 skinned 相位提交 `:17016/:15575`、`travelled_track` 扩展、退役积分契约、产品级三路径抓帧与注册、prop/vehicle 地面速度解析。**产品接线已合入（`a12a6c48`，`--tick-phase-pure` 默认关）：** 回退 seek 清理、`phaseAt` 替换、非玩家相位提交、`travelled_track` 扩展、积分契约降级；`PHASE-SEEK-CHECK=PASS`（32 断言）、变异红、OFF 两族 SAME、产品 `tickphase`/`tickphase-np` 实证。**仍余**：item 6（`verify-all` 注册 + 产品级三路径抓帧）、item 7（prop/vehicle 地面速度 300 fallback）、`R-D26-SNAPSHOT-1`（玩家相位仅在 exact Available 快照激活；放宽到 Checkpoint 需所有者裁决）。** **2026-12-02 增量（task/d26wire）**：`travelled_track` 的类掩码已扩到共享 `skinnedEntityKindForClass()` 的全部 skinned 类（新增 `PhaseTickTrack::appendTravelled` 供加载期 track）；`animation_clock.cpp:90-149` 已标为 LEGACY/OFF-state fallback，具名建议 **R-D26-SWITCH-1**（`--tick-phase-pure` 维持默认 OFF，待产品三路径 + 两族 re-pin）。**2026-12-02 19:34 所有者汇报：D-26 运行层+接线+Checkpoint widening 已合入（`33be80b9`）**——`R-D26-SNAPSHOT-1`（玩家纯相位放宽到 Checkpoint，按三路径+两族复核裁决）已落地；剩余 ①②③ 与 prop 地面速度的 `main.cpp` 接线在 `native/patches/d26-main-cpp-wiring.patch`（F 应用）；prop/vehicle ground speed 来源仍需 owner 裁决，**D-26 其余细项仍开放**。**
>
> 五项互相独立，可并行开工，各自独立 worktree 实现，合入仍须其三件套齐备。

7. **`CA-03`（E，`task-27`）（已完成并合入：`5845d4b5`）**：光照图 0..4 编码 × OVERBRIGHT 2.0（消除暗部色带，与 `LT-1..4` 共同构成 Clean-Matte 完整闭环）。
8. **`CA-02c`（B / F，`task-24`）（已完成并合入：`42192c7f`）**：单点插值接入（所有消费者读同一份，OFF 逐字节不变）——P0 行读取器对等（`VectorXY` z 兄弟 + `preferCandidate` 排序；z 错配 1216→0）、分数 tick、bracket API、写回 helper；OFF 两族 SAME，ON 可见玩家帧 `b7bb34e8…` ≠ OFF `60ad1620…`（1277 条 `src=lerp`），变异 M1（frac=0）`52f566c3…` 偏离正确 ON 基线；探针 54/54 + 146、CA-02b 门禁 PASS。
9. **`D-32 (a)+(c)`（C / F，`task-21`）（已完成）** + **`D-22`（F，`task-20`）（已完成并合入：`0b1970c3` + `ef5ad2a3`）**：抓帧确定性固化（(a) tick 64161 同完整 argv 连跑 10 次，SHA 10/10 = `cb21645a…`，`evidence/d32/ten-run-determinism.txt`）+ 门禁不改写用户配置与显式 exe（7 脚本 settings 隔离 + `entity-material-check` 绝对路径；`ENTITY-MATERIAL=PASS`、真实配置 `LIVE_SAME=yes`，`evidence/d22/d22-verification.txt`）。
10. **`G0-1..G0-4`（F，`task-16..19`）**：拆分 `main.cpp`（选项表 / `wWinMain` / 相机挂接点 / 插值插入点），降低并行合并冲突。**G0-3 已完成并合入（`c62178e4`）**：每帧 HUD/相机块（camera trace、setPlaybackState、controls sync、results click、title/minimap/timeline/broadcast、hudApplyLive）搬入 `hud_shell.cpp`；`writeMetrics` 留在 main 紧随其后；跨帧 minimap 姿态引用传入，标题刷新 lambda 以 `std::function` 传入。证据：构建 0；两个 exe 两族 pin SAME；`WARN-GATE=PASS`；HUD 轨迹确定性行一致，唯一差异是变化打印的 `title:/spectate:` 行，且同一 exe 双跑也差（alpha 1179 vs 1183）。**G0-4 已完成并合入（`824d9aff`）**：纯引用式 `DemoSession`（0 改名），demo 打开/资源根/缓存哈希/schema/header/index/scan/插值索引/analysis/资源引用循环按原序搬入 `demo_session.cpp`，`arm-before-scan` 保持，工作区绑定留 main。证据：构建 0；两族 pin SAME；`WARN-GATE=PASS`；`playback-error-paths` 33 PASS/2 红（D-first/E-timeline）与 `demo-clock` A5 在 G0-3 对照 exe 上同样复现（既有），demo-clock m1–m4 变异全抓。**main.cpp 的机械可搬部分到此完成**；`main_cli`/`playback_loop`/`scene_frame` 需先出新设计文档再动（G0-5+）。**G0-2b 已完成并合入（`9d482a06`）**：退出摘要 H13 与 N12-C 眼统计搬入 `diagnostics.cpp`；`CameraEyeStats` 移入 `main_internal.h`，匿名命名空间的 follow/spectate/camera 计数经 `ExitSummaryInputs` 传值/引用；`runShutdownPersistence` 留在 main 两段之间。证据：构建 0；两个 exe（G0-2a/G0-2b）两族 pin 均 SAME；45 行退出摘要逐字节一致（掩码实时 `prog=/focus=`；alpha 未掩码也一致），同 exe 双跑对照确认这两字段是唯一运行间抖动；`WARN-GATE=PASS`。**G0-2 完成；下一项 G0-3 `hud_shell`**。**G0-2a 已完成并合入（`445fa28d` + `897864ad`）**：capture 武装/读数/退出三块搬入 `capture_export.cpp`（`PostQuitMessage`/`continue` 留在调用方，可变输入全引用）；`quiet-capture` 的 m3 锚点改为双参并指向新 TU、按文件备份/恢复；探针新增 trace 路径掩码（第三个既有门禁缺陷）。证据：构建 0；`FRAME-CAPTURE=PASS` + 变异 2/2 红；`QUIET-CAPTURE=PASS`（pinned + headless live，device-pair=SKIPPED）；m3 变异 `capture_written/exit/bmp` 三红；两族 pin SAME；`WARN-GATE=PASS`、`BUILD-IDENTITY=PASS`、`AUDIT-TREE=PASS`。**G0-2b（diagnostics）为下一项**。`quality-audit` 因缺失 `autorecord_2026-07-02_13-26-46.dem` 仍红（缺输入，非本改动）；`quiet-capture --device` 臂因本机音频设备与门禁环境期望不符而红（既有环境依赖）。**G0-2 搬迁方案已出并经所有者批准（`docs/reports/G0-2-EXTRACTION-PLAN-2026-12-01.md`）**：实测四块（capture 武装 19892-19998、读数/退出 20211-20297、退出摘要 20358-20568、眼统计 20584-20612）、`CapturePlan` 引用字段、四个 `[&]` lambda 不搬、退出 `continue` 必须留在调用方；**同提交须修 `quiet-capture` 的 m3 过期锚点与单 `MUTABLE` 缺陷**。实现顺序 G0-2a capture → G0-2b diagnostics。**G0-1 已完成并合入（`63ea0a1d`）**：`docs/G0-1-DESIGN.md` 实测 20,618 行、`wWinMain` 16,856 行、14 个区域；建议模块 `capture_export` / `diagnostics` / `hud_shell` / `demo_session`（tail-first），`playback_loop` / `scene_frame` / CLI 表暂缓；列全 43 个变异锚点、10 个结构 grep、以及只 hash/看 mtime `main.cpp` 的「盲区」脚本（新 TU 必须加入其列表）。**DB-3 裁决（2026-12-01）**：A 恢复历史基线、B git 跟踪 106 MB 基线、C 漂移由 F 带归因重钉；执行中。**hole-trace 复核**：`map-geometry-lighting-check.sh` 16 条 FAIL 全部来自旧二进制 `a4089a62`（早于 `4526902d`），且多数是 11 月以来真实画面/刷模型漂移与 open-sky 2× 平涂的仪器问题；符号修复只影响诊断，不重钉；待缺失录像恢复后再单跑。

11. **第一人称与射击体验补完批（owner 2026-12-02 直接指示，插在本轮 Phase 3 收尾，优先于 Phase 4）**：

> 2026-12-02 用户直接指示：第一人称武器与开枪动作默认开启——**覆盖本清单原先"A11/A12 默认翻转是所有者待决项，等 M2 统一翻"的安排**，按最新指示提前到本批次执行；M2 其余默认翻转项（如把 clean-matte 设为默认视觉档）仍按原计划等 Phase 1–3 全绿。另需补齐换弹动作、切枪动画、视角切换过渡、子弹轨迹开关、玩家饰品开关、第一人称准心，并要求一个设置面板统一承载这些开关。

   a. **A11+A12+`--first-person` 默认翻转：2026-12-02 18:58 所有者汇报已合入并推送（`835e9582`）——CLOSED**。`g_cliFootOrientation`/`g_cliGestureLayer`/`g_cliFirstPerson` 三者默认值 `false`→`true`；两族 pin 仍 SAME；`A11-FOOT-ORIENTATION` 门禁 PASS；`A12-GESTURE-LAYER` 按新语义（见本节 b 项核实结论：A12 驱动第三人称身体，不驱动第一人称 viewmodel）更新后 PASS（默认态 `af148ca1…`、off 态 `042e3d6e…`）；默认轨迹新增 `viewmodel: first-person on`。
   b. **A12 换弹动作覆盖范围：2026-12-02 18:25 只读核实完成，结论与原猜测相反**。`animation_gesture.h:81-83/370-384` 把 `kAnimEventReload/ReloadLoop/ReloadEnd` 路由进 `GestureSlot::AttackAndReload`，与开枪共用同一个 A12 开关——不是新功能。实读 `main.cpp:17508-17635` 调用点上下文：该循环构建的 `request`（含 `request.pose`/`request.blendLayers`/`request.action`，紧邻 A11 脚部朝向、posegrid 混合逻辑同一个 `instance` 循环）是**玩家实体的整条身体骨骼姿态请求**，即第三人称世界模型骨骼——A12 的 `request.action.sequence/cycle` 写的正是这个请求。
     再查第一人称 viewmodel 路径（`main.cpp:19263-19280` `findViewModelAnimationInput`，`entity_model.cpp:430+`）：viewmodel 的手臂动作完全读取 **ViewModel 实体自己联网的 `m_nSequence`**（demo 录像自带的值），函数签名和实现都没有引用 `runtime.gesture`/`request.action` 或任何 A12 状态——两条路径互不相干。
     **结论（推翻原 main.cpp:17635/:17729 注释周边的猜测）**：A12 换弹手势驱动的是**第三人称身体骨骼**，不是第一人称视角模型；第一人称手臂动作目前由demo 原始录制的 `m_nSequence` 独立驱动，完全不经过 A12 状态机。实际影响：开 `--gesture-layer on` 能让第三人称看到的换弹动作生效，但同时开 `--first-person on` 看到的第一人称手部动作**不会**跟着变——除非 demo 本身录到了该 ViewModel 实体当时切过的 `m_nSequence`。这条影响了 A13（切枪动画）的落点：holster/deploy 过渡如果要在第一人称手臂上可见，必须新建一条单独路径去驱动 ViewModel 的 `m_nSequence` 或等效机制，不能挂在 A12 已有的身体 `request` 上。
   c. **A13 切枪动画（holster/deploy 序列与过渡）：时长公式已按 `[S]` 核实，待实现**。全仓库现无任何 holster/deploy 选择逻辑（已核实零命中），需新开发。`[S]` `tf_weaponbase.cpp:1026-1130` `CTFWeaponBase::Deploy()` 实测公式：`flWeaponSwitchTime=0.5f`（:1052）、`flDeployTimeMultiplier` 默认 `1.0f`（录像回放无玩家属性加成，多数武器取默认值；`MAX(...,0.00001f)` 下限见 :1100）、`flDeployTime = flWeaponSwitchTime * flDeployTimeMultiplier`（:1101，默认即 **0.5 秒**，这是"切枪后可以开火"的硬计时，`m_flNextPrimaryAttack` 据此推 :1114）、viewmodel 动画播放速率 `flPlaybackRate = Clamp((1/flDeployTimeMultiplier)*(0.67/flWeaponSwitchTime), -4, 12)`（:1102，默认即 **1.34×**，含义是把本身按 0.67 秒做的 `ACT_VM_DRAW` 序列加速播到 0.5 秒）。`[S]` `tf_weaponbase.cpp:998-1021` `CTFWeaponBase::Holster()`：**没有自己的计时覆盖**，只做 honorbound 伤害结算后直接调 `BaseClass::Holster()`——说明 holster 过渡的实际时长不是一个写死的数，是**该武器模型自带的 `ACT_VM_HOLSTER` 序列长度**（烘焙在 .mdl 里）。因此实现必须从已加载模型读取该序列的真实播放时长（`model_loader`/`viewmodel.h` 现有的序列查找接口应可取到），不能凑一个通用数字；`ACT_VM_DRAW` 同理可直接读序列长度核对是否接近 0.67s×(1/1.34)=0.5s 的播放结果。独立 worktree。
     **详细开工步骤（2026-12-02 19:02 规划，worktree 建议新开 `t9X-a13switch`）**：
     1. [S]核实序列真实时长：先查 `model_loader.h`/`.cpp` 现有的按名取序列接口（`entity_model.h` 的 `ViewModelAnimationInput`/`ViewModelAnimationOutcome` 已有按索引取 `AnimationBinding::sequences[i]` 的路径），确认能否按序列名子串（含 `holster`/`deploy`，或按激活标签 `ACT_VM_HOLSTER`/`ACT_VM_DRAW`）在 arms 模型（`c_<class>_arms.mdl`）表里查到对应序列号，再用其 `frameCount/fps` 算真实播放时长（同 A12 路径 `main.cpp:17614-17615` 的 `durationTicks = frameCount/fps*tickRate` 算法）。若某把武器模型没有专门的 holster/deploy 序列（只有待用/射击序列），要标 `UNVERIFIED` 并退化为不做过渡（直接切换，不编时长）。
     2. 新建 `native/include/viewmodel_switch.h` + `native/src/viewmodel_switch.cpp`（仿 `animation_gesture.h` 的小文件模式，不并入 main.cpp）：`WeaponSwitchState` 记录上一帧的武器 entityIndex、切换发生的 demo tick、阶段枚举 `{None, Holstering, Deploying}`；驱动函数 `advanceWeaponSwitch(state, currentWeaponEntityIndex, tick)`，武器 entityIndex 变化时置 `Holstering`，经过旧武器 holster 序列真实时长后切 `Deploying`，经过新武器 deploy 序列真实时长后回 `None`。
     3. 过渡期内的动画来源：`Holstering` 阶段用**上一把武器**的 arms 模型 + 其 holster 序列采样；`Deploying` 阶段用**当前武器**的 arms 模型 + 其 deploy 序列采样；`None` 阶段完全交还现有 `findViewModelAnimationInput`/`m_nSequence` 路径，不接管。
     4. main.cpp 接线点（**F 落刀，不得其他代理并发改**）：`main.cpp:19276-19330`（`if (viewModelRequested) { ... lookup = findViewModelAnimationInput(...) }`），在读出 `animationInput` 后加一层判断——若 `WeaponSwitchState` 不是 `None`，用步骤2的过渡序列/cycle 覆盖 `animationInput.sequence`/`.cycle`，否则保持现有读法不变（保证 off 态逐字节不变）。
     5. CLI/设置：`--switch-animation on|off`，建议默认 `on`（这是本批用户明确要的新体验，无历史像素包袱，但仍需新钉 on/off 两条基线）；`main_cli.h` 加 `g_cliSwitchAnimation`。
     6. 三件套验收：①off 态与现状逐字节一致（SAME）；②on 态做一个武器切换瞬间的截帧对比，应观察到旧武器手臂先收回（holster 姿态）再新武器举起（deploy 姿态），而非瞬间跳变，新建 `viewmodel-switch-check.sh`；③变异测试破坏时长计算或阶段切换条件必须让门禁红。
   d. **A14 第一⇄第三人称视角切换：所有者 2026-12-02 17:44 裁决——维持瞬切，不做过渡动画**。现状本就是瞬切（`native_ui.cpp` 相机状态机硬切；`camera_director.h:100` "returns to first-person" 是瞬切语义），与 TF2 原版行为一致；11-23 设计文档里参照 CS2 的"0.6–1.2s 弧线"过渡方案作废，不再推进。**CLOSED（不做）**。
   e. **A15 子弹轨迹开关：所有者 2026-12-02 17:45/17:47/18:02 三次裁决——风格化拖尾线特效，非原版还原，视觉参数已对照 `[DA]` wombo14/tf2-demo-analyser 本机完整源码核实**。现有 `projectileTrajectory`（`settings_store.cpp:161/234`）是选中玩家的火箭/粘弹等**已联网实体**的轨迹覆盖层，不是 hitscan 子弹拖尾；仓库搜"tracer"零命中。明确为自定义视觉效果（风格化拖尾线），**不标 `[S]`、不冒充原版还原**：hitscan 子弹（撞击瞬间到达，无逐tick位置）需要从开火事件（`CTEFireBullets`，`effects_timeline.h` 已解析但仅计数未渲染）合成一条短时存在的轨迹线——起点取武器枪口/眼位，终点取命中点或最大射程方向。**`[DA]` 核实结果（`docs/REF-TF2-DEMO-ANALYSER-2026-11-20.md` §2.1/§2.2，2026-11-20 既有复查）**：该项目确实渲染"弹道线与命中点"，管线里有专门的 `TRACE` GLSL 着色器（`src/player/renderer.rs`），证明"开火合成一条短时轨迹线+命中点"是这个问题空间里已有先例的设计方向，不是我们凑的。**但本机当前只有这份复查文档，没有该项目的 `.rs` 源码副本可读**（`_refs/` 下只有 TeamFortress2/tf2_src，未见 tf2-demo-analyser 的源码目录），复查文档当时聚焦 N18/N11 两个问题，没有记录 `TRACE` 着色器的具体线宽/颜色/淡出时长数值——这些数值本来也拿不到：项目 GPLv3，`[DA]` 规则是"只对算法、不抄代码"，数值风格参数属于实现细节而非算法，仍需产品侧自定（线宽/颜色/淡出时长待定），不能从这份文档里引用不存在的数字。若要进一步参考其分段/淡出算法思路，**2026-12-02 18:02 用户提供本机实际路径 `C:\Users\Administrator\Desktop\TF2-Demo-Analyser-build-4\Demo Analysis\source`（完整 Rust 源码，非之前复查文档凭截图推断），已读取 `src/player/view.rs` 的 `traces()` 函数（:2488-2557）与 `src/player/renderer.rs` 的 `TRACE` 着色器，取得真实视觉参数（仅记录数值供自定义实现参考，不照抄代码，遵守 GPLv3 `[DA]` 规则）**：
     - 轨迹存在时长：`TRACE_SECONDS=0.6` 秒（view.rs:80），淡出是线性 `fade = 1.0 - (已过时间/0.6s)`（:2508），不是指数衰减。
     - 线宽：`TRACE_WIDTH=0.0025`（按到摄像机距离的比例缩放，让近处和远处看起来一样粗，:177）、`TRACE_MIN_WIDTH=0.15` 世界单位下限（:178）；投射物拖尾比子弹线宽 `TRAIL_WIDEN=2.2` 倍（:180，本项目不适用，我们子弹轨迹只对标 hitscan 这一支）。
     - 颜色按命中类型分支（:2523-2528）：暴击 `[1.0, 0.85, 0.35]`（金黄）、红队非暴击 `[1.0, 0.45, 0.35]`、蓝队非暴击 `[0.45, 0.75, 1.0]`、其余（如無队伍信息）`[1.0, 1.0, 0.85]`（近白）。
     - 透明度不是单一值，`push_strip(..., [0.9*fade, 0.3*fade], 1.0)`（:2529）传了两个 alpha（起止两端不同强度，让线段本身带一点近头亮、远尾暗的渐变，不是均匀一条线）。
     - 起点取武器枪口（`muzzles` 缓存，命中记录里的 muzzle 位置，:2513），枪口数据不可用或太远时才退回眼位+固定偏移（:2514-2522）——与我们原裁决"起点取武器枪口/眼位"方向一致，但口径是"优先枪口，眼位只做兜底"，不是两者并列。
     - 命中点/未命中终点沿用现有 `BULLET_RANGE` 类的最大射程回退（该项目 `BULLET_RANGE=8192.0`，与我们 TF2 常识一致，可做参考上限，非强制抄用）。
     以上数值作为**风格化参数的起点草案**而非强制规范（产品侧仍可调整线宽/颜色/淡出曲线），实现时独立重写，不摘抄 `view.rs`/`renderer.rs` 原文。需用户提供该项目源码（或指出本机实际路径）后才能再查。独立开关（如 `--bullet-tracer on\\|off` + 设置项 `bulletTracer`），不与现有 `projectileTrajectory` 复用，默认建议先 `on`（与"子弹轨迹也要可以开关"的原始诉求一致，开关本身默认态待设置面板统一裁决）。独立 worktree。
     **详细开工步骤（2026-12-02 19:02 规划，worktree 建议新开 `t9X-a15tracer`）**：
     1. 先读 `effects_timeline.h`/`.cpp` 的 `addFireBulletsEvent`（已解析 `CTEFireBullets`，见 `effects_timeline.h:56-58`）实际解出的字段——需只读核实它是否携带开火者实体、起点（眼位或武器位置）、瞄准方向/角度三者齐全；若角度缺失需从同 tick 的玩家视角（`EntityState` 的 `m_angEyeAngles` 类字段，参照 A12 核实时用过的 `rankPropertyCandidates` 路径）兜底补全。
     2. 新建 `native/include/bullet_tracer.h` + `native/src/bullet_tracer.cpp`，仿照 `projectile_overlay.h` 的 `TrajectoryBuildRequest`/`buildProjectileTrajectoryPoints` 模式：`BulletTracerBuildRequest{ selectedPlayerEntity=-1, lingerSeconds=0.6 }`（0.6 秒取自 `[DA]` 核实的 `TRACE_SECONDS`，见本节 e 项正文）、`buildBulletTracerSegments(summary, sceneTick, request)` 返回 `vector<BulletTracerSegment>{start, end, teamColor, fadeAlpha}`。
     3. 渐变与颜色按已核实的 `[DA]` 草案实现（线性淡出 `fade=1-(elapsed/0.6s)`；颜色按队伍/暴击分支；起点优先取武器枪口位置、枪口数据缺失才退回眼位+偏移），参数集中放在本文件顶部的 `constexpr` 常量区，方便产品侧后续单独调整而不翻实现代码。
     4. 渲染接入：仿照 `native_renderer.h:1237` 的 `setProjectileTrackPoints`，新增 `setBulletTracerSegments(const std::vector<BulletTracerSegment>&, std::int32_t tick)`，复用现有轨迹渲染通道的线段绘制管线（同一 shader pair，不新开 pass），避免和 T53 轨迹覆盖层抢资源。
     5. main.cpp 接线点：紧邻现有 `--projectile-trajectory` 的 `TrajectoryBuildRequest` 构建处（`main.cpp:19790` 附近），新增一段独立的 `if (persistent.render.bulletTracer) { ... }`，与投射物轨迹**并列不复用**（两者语义不同：一个是已联网实体真实位置、一个是 hitscan 合成的视觉特效）。
     6. CLI/设置：`--bullet-tracer on|off`，`settings_store.h`/`.cpp` 加 `bulletTracer` 字段（沿用 `projectileTrajectory` 同样的 false-fallback 读法，但默认建议 CLI 层 `on`——与用户原始诉求"子弹轨迹也要可以开关"一致，具体默认态留给 h 项设置面板统一裁决前先定为 on）。
     7. 三件套：①off 态逐字节 SAME；②on 态选一局有明显连续开火的录像（如霰弹枪/机枪职业），截帧应能看到轨迹线出现并在 0.6 秒窗口内淡出，新建 `bullet-tracer-check.sh`；③变异测试破坏淡出公式/颜色分支必须让门禁红。
   f. **A16（新）玩家饰品显示开关**：目前 `wearable_instance.cpp` 无条件渲染（`main.cpp:18905` trace 行没有开关位）。加一个默认 `on` 的开关（如 `--cosmetics on\\|off` + 设置项 `cosmetics`），`off` 时跳过该渲染调用；三件套照常走（`off` 为新默认行为需新钉基线，`on` 走既有基线）。
     **详细开工步骤（2026-12-02 19:02 规划，worktree 建议新开 `t9X-a16cosmetics`）**：
     1. 先只读定位真正的饰品收集入口：`main.cpp:18908` 的 `traceFmt("scene: cosmetics on=1 ...")` 是统计输出，不是绘制开关位；需往上找到调用 `wearable_instance.cpp` 里实际枚举/绘制 wearable 实例的那段循环（`cosmeticExamined`/`cosmeticRenderable`/`cosmeticDrawn` 等计数变量的赋值源头），开关应加在循环入口而不是 trace 行上，否则统计行会继续打印但画面没变。
     2. `main_cli.h` 加 `g_cliCosmetics`，默认 `true`（用户要求可开关、不是默认关闭）；`settings_store.h`/`.cpp` 加 `cosmetics` 字段。
     3. main.cpp 接线点：在步骤1定位的循环入口加 `if (!tf2::native::main_internal::g_cliCosmetics)` 判断，保证 off 时连 examined 计数也归零（不是"算了但不画"，是"直接不进入这段逻辑"，和 A12/A11 现有开关的写法一致）。
     4. 三件套：①on 态（新默认）与现状逐字节一致（因为饰品本来就一直在画，SAME 基线不变）；②off 态是**新基线**，需要新钉一版无饰品画面的 pin；③变异测试破坏开关判断必须让门禁红。注意这与 c/e/g 三项相反——A16 的"没有历史像素包袱"说的是 off 态，不是 on 态。
   g. **A17 第一人称准心：所有者 2026-12-02 18:21 裁决——样式取用户本人 TF2 准心切换配置里最常用的 `seekerOL`**。仓库零 "crosshair" 命中，需新开发。用户本机 `D:\SteamLibrary\steamapps\common\Team Fortress 2\tf\custom\crosshairs\`（Crosshair Switcher 插件，每把武器一个 `tf_weapon_*.txt`，共 66 个武器脚本、288 种可选样式贴图）实测统计：`seekerOL` 覆盖 24/66 把武器（霰弹枪、医疗枪、近战武器等大多数），是用户实际使用频率最高的样式，用户确认选它。
     **已读取真实贴图并解码验证样式**（`materials/vgui/replay/thumbnails/seekerOL.vtf`，64×64 DXT5 压缩，手工解析 VTF 7.2 头+DXT5 块解码，非目测截图猜测）：两条向内弯曲的括号状弧线分布在准心左右两侧（形似 "( )"），正中一个小圆点；像素为**白色填充+黑色描边**（"OL" = outline，黑边保证在任何背景色/地图亮度下都能看清轮廓，不会被背景同色淹没），无额外装饰。
     实现要点：`--first-person on` 且相机处于第一人称时，在屏幕中心绘制该图案（Direct2D/DirectWrite 路径下用矢量弧线+圆点重绘，不是贴图采样，避免引入 Valve 素材文件到仓库——参照 §0.1 GPL/发布边界规则，只借用"两弧+点、白底黑边"这个视觉设计，不拷贝 .vtf 原始像素数据）；大小按视口高度等比缩放（可参照同一套配置文件里 `view.rs` 的 `CROSSHAIR_SCALE = 32/480` 做法，按屏幕高度百分比定义，而非固定像素值）；不随第三人称显示。
     **详细开工步骤（2026-12-02 19:02 规划，worktree 建议新开 `t9X-a17crosshair`）**：
     1. 新建 `native/include/crosshair_overlay.h` + `native/src/crosshair_overlay.cpp`：纯函数 `buildCrosshairPrimitives(viewportWidth, viewportHeight)` 返回一组 `HudPrimitive`（复用 `hud_import.h` 已有的图元结构，不新发明一套绘制系统），按已解码的 seekerOL 真实比例关系（两条向内弯曲弧线分居左右、正中一个小圆点，白底黑边）用线段/小矩形近似拼出矢量图案——弧线可用 6-8 段短线逼近，不需要真贝塞尔曲线。
     2. 尺寸基准仿照 `[DA]` 核实出的 `CROSSHAIR_SCALE = 32/480`（按屏幕高度百分比，而非固定像素），保证不同分辨率下准心大小一致。
     3. 渲染接入：复用 `native_renderer.h:1858` 已有的 `setHudPrimitives(const std::vector<HudPrimitive>&)` 机制提交图元，不新开渲染 pass。
     4. 触发条件：每帧检查 `g_cliFirstPerson` 开且 `g_cameraMode.mode() == CameraMode::FirstPerson`（`native_ui.cpp:498` 已有该枚举值），满足则调用步骤1函数并 `setHudPrimitives`；否则传空列表清除（同现有 HUD 开关的「空列表=禁用通道而非 enabled 置假」写法，见 `native_renderer.h:1855-1857` 注释）。
     5. CLI：不新增独立开关，跟随已有 `--first-person on|off`（用户没要求对准心单独开关；若后续要独立关闭，再加 `--crosshair on|off`）。
     6. 三件套：①第三人称/非first-person 态完全不绘制，与现状 SAME；②`--first-person on` 且相机为第一人称时截帧应能看到准心出现在屏幕正中，新建 `crosshair-check.sh`；③变异测试破坏触发条件判断或尺寸公式必须让门禁红。
   h. **SET-1（新）设置面板**：以上开关目前只能靠命令行或手改 `settings.ini`，无图形界面（`native_ui.cpp`/`main_ui.cpp` 现无 `BS_AUTOCHECKBOX`/按钮类控件，全新工作）。至少需要：第一人称武器与动作（含开枪/换弹）、切枪动画（A13 落地后再加）、子弹轨迹（A15）、玩家饰品（A16）四个复选框，改值即写 `settings.ini` 并热应用（沿用 `saveSettings`/`loadSettings` 的"asked"字段模式，新键写法照 CA-04/N18 先例，不得让旧 ini 文件因新键污染既有像素基线）。
     **详细开工步骤（2026-12-02 19:02 规划，worktree 建议 c/e/f 各自开关名合入后再开 `t9X-set1panel`，骨架可先搭）**：
     1. UI 框架复用现有模式：`main_ui.cpp:303-311` 的 `createNativeUiControls` 已有一个 `make()` lambda 封装 `CreateWindowExW`，按同样的 planner 驱动几何（DPI 感知）新增一个设置面板（建议做成模态对话框而非再加一排主窗口控件，避免和现有工具栏布局抢位置），复用 `make(L"BUTTON", ..., BS_AUTOCHECKBOX, id, x, y, w, h)` 的写法加 4 个复选框：第一人称武器与动作（`g_cliFirstPerson`+`g_cliGestureLayer`+`g_cliFootOrientation` 三者一个勾选位，因为用户是把它们当一组开的）、切枪动画（A13 落地后再加，初版骨架可先放一个禁用态占位）、子弹轨迹（A15）、玩家饰品（A16）。
     2. 打开入口：菜单栏新增「设置」项（若现有菜单栏骨架已有占位则直接挂；若没有，先只做一个独立快捷键触发，比如 `Ctrl+,`，避免把菜单栏设计也卷进本项范围）。
     3. 初始化：对话框打开时从当前 `PersistentSettings`（`loadSettings()` 已读入的那份运行期副本）读四个字段设初始勾选状态；`WM_COMMAND` 里勾选框状态变化时更新内存中的 `RenderSettings` 对应字段并立即热应用（不等对话框关闭）。
     4. 落盘：复选框变化时调用 `saveSettings`，沿用 `settings_store.cpp:212-224` 的"asked"字段模式（`(value || hasKey(file, key)) && writeBool(...)`），确保从未碰过这些新键的旧 settings.ini 在其它字段不变的前提下不会被意外写入新键。
     5. 三件套：这类纯 UI 功能性验收为主，像素断言意义有限（是叠加面板不是世界渐变）；参照 `camera-ui-check.sh` 之类现有 UI 门禁的做法，新建 `settings-panel-check.sh` 断言：面板能打开、四个勾选框初始状态与 ini 读值一致、勾选后对应 CLI 行为开关确实翻转（可通过读 trace 行验证，比如翻转饰品勾选框后 `scene: cosmetics` 计数应归零/恢复）。变异测试破坏勾选框与设置字段的绑定关系必须让门禁红。

> 八项大部分互相独立：a/b 几乎零成本；c/d/e/f/g 各自独立 worktree 并行；h 依赖 c/e/f 的最终开关名定下来才能画复选框，但面板骨架可先搭。合入仍各自走三件套；f/g/h 这类纯新增没有"旧画面须 SAME"的历史包袱，但仍需新钉基线。

> **2026-12-02 18:58 所有者汇报（本批次进展）**：a 项（A11+A12+first-person 默认翻转）已合入推送（见上）；DB-1/DB-4b/DB-3.text（Phase 3 五项批次，见本节 1/2 条目）同批合入推送。**本批接触文件子集验证全过**：repin、A11、A12、dynamic-brush、phase-seek、db1 parity、budget、pin-only 全部 PASS（按 `OWNER-RULING-2026-12-02.md` 第5条裁决，不跑全链 verify-all/verify-release）。**仍在进行**：A8（8向移动混合）长时间等锁，尚未完成；b/c/d/e/f/g/h（换弹覆盖范围已核实、切枪动画、子弹轨迹、玩家饰品开关、第一人称准心、设置面板）均未开工，c/e/f/g 的具体规格见本节 b–g 小项正文。

> **2026-12-02 19:34 所有者汇报（本轮收尾，全部合入并推送）**：
> | 范围 | 提交 |
> |---|---|
> | G0-1..G0-4 main.cpp 拆分 | `63ea0a1d` → `824d9aff` |
> | DB-1（QAngles + 参考重生成 + lifecycle + A1） CLOSED | `eff2c2a1` / `25d67f81`+`5a155649` / `ef232c11` / `caa10d8b` |
> | DB-4a/b 动态 brush trace + 绘制 CLOSED | `14fe6f6a` / `c5663c09` |
> | D-26（运行层 + 接线 + Checkpoint widening） | `2c6952dd` / `a12a6c48` / `33be80b9` |
> | D-28 / D-29 | `1f57958b` / `3102449c` |
> | A8（8向移动混合）CLOSED / A11+B-1 CLOSED / A12（手势层完整实现）CLOSED | `9f959ede` / `1bcd06f8` / `59a5e936` |
> | 三项默认翻转（第一人称/脚部/手势） | `835e9582` |
> | DB-3 `.text` 最终重钉 | `43f83c08…`，`--pin-only --require-pin PASS` |
> | 清单/现状/裁决存档 | `ffef6568` 等 |
>
> **2026-12-02 20:11 停工交接快照（均停留在各自功能分支，均未合入 `task/merge-all`，`main.cpp` 均未接线）**：
> | 项 | Worktree / 分支 | 最新提交 | 已验证（模块级 / 单测 / Lint） | 未验证 / 阻塞（`NOT RUN` / `FAIL`） |
> |---|---|---|---|---|
> | **A13 切枪动画** | `t93-a13` / `task/a13` | `651a63a9` | `bash -n` PASS；`GATE-LINT=PASS`；`A13_SKIP_PRODUCT=1 bash viewmodel-switch-check.sh` → `A13-VIEWMODEL-SWITCH=PASS`（18/18 `/W4 /WX`，4/4 变异红） | `main.cpp` 接线 `NOT RUN`；产品端到端截帧与 OFF pin parity `NOT RUN`；`warn-check.sh` `NOT RUN` |
> | **A15 子弹轨迹** | `t94-a15` / `task/a15` | `6845d8fd` | `bash -n` PASS；`GATE-LINT=PASS`；`A15_SKIP_PRODUCT=1 bash bullet-tracer-check.sh` → `A15-BULLET-TRACER=PASS`（12/12 `/W4 /WX`，4/4 变异红）；`build-target.sh tf2_demo_native` `rc=0` | `warn-check.sh` 失败（`WARN-GATE=FAIL reason=compile-failed tus=187`，bare Git Bash 未加载 MSVC 环境）；`main.cpp` 接线 `NOT RUN`；产品端到端截帧/trace `NOT RUN` |
> | **A16 玩家饰品开关** | `t95-a16` / `task/a16` | `ffef6568`（未改动源码） | 只读实测确认 `main.cpp:4424/5211-5227` 已有 `--cosmetics basic|off`（默认 `Off`）；所有者在先裁决允许默认翻 `Basic` + `--cosmetics on` 别名 + 重钉 pin；`.scratch/a16-probe` `sw_off.bmp` vs `sw_basic.bmp` 实测 `diff_total=6518` px | 源码默认翻转、`--cosmetics on`、`cosmetics-check.sh` 均未编写（`NOT RUN`） |
> | **A17 第一人称准心** | `t96-a17` / `task/a17` | `60c59145` | `bash -n` PASS；`GATE-LINT=PASS`；`bash crosshair-check.sh --selftest-geometry` → `CROSSHAIR-SELFTEST=PASS`（480p=32, 720p=48, 1080p=72, 100p=16, 62 Rects） | `main.cpp` 接线（须带 `!g_debugCamera && !chaseCameraActive()`）`NOT RUN`；完整三件套产品门禁与变异 `NOT RUN`；`build-target` / `warn-check` `NOT RUN` |
> | **SET-1 设置面板** | `t97-set1` / `task/set1` | `dac122b1` | `bash -n` PASS；`GATE-LINT=PASS`；`SET1_SKIP_PRODUCT=1 bash settings-panel-check.sh` → `SETTINGS-PANEL=PASS`（`/W4 /WX` 探针全过，3/3 变异红，源码逐字节恢复）；子智能体曾测 `build-target tf2_demo_native` `rc=0` 与 `LIVE_SAME=yes` | 本轮改完 `settings-panel-check.sh` 链接列表后未重跑 `tf2_demo_native`、`warn-check.sh` 与含产品段的完整 `settings-panel-check.sh`（`NOT RUN`）；`main.cpp` 启动绑定与 `WM_COMMAND`/`WM_KEYDOWN` 接线 `NOT RUN` |
>
> **磁盘与清理**：已清理 43 棵干净已关闭 worktree 及 `.scratch` 临时树（保留脏 tree `t44-lt4-r2`、`t70-g03`、`t71-g04`），`D:` 可用空间由 ~26 GB 恢复至 **60 GB**；`verify-all.lock` 已释放。
> **按所有者安排留后**：A12 换弹动作覆盖范围的核实结论已记录在本节 b 项（第三人称身体骨骼而非第一人称 viewmodel），不需要再查；`verify-all`/`verify-release` 全链与 M2 统一默认档仍按 `OWNER-RULING-2026-12-02.md` 第5条裁决延后，不在本轮触发。

> **2026-12-02 20:40 所有者汇报（五功能集成完成）**：A13/A15/A16/A17/SET-1 五支功能分支已全部合入 `task/merge-all` 并由 F 统一接线 `main.cpp`（`0ba34378`），集成构建 0/0。五项门禁在集成构建上全过：`A13-VIEWMODEL-SWITCH=PASS`（tick 4842）、`A15-BULLET-TRACER=PASS`（segments 1/0，on/off 帧不同；同时修复 TE FireBullets `m_vecAngles[0]/[1]` 解码）、`A16-COSMETICS=PASS`（默认 on，off delta 6518 px）、`CROSSHAIR-CHECK=PASS`（第一人称居中，四种抑制零像素）、`SETTINGS-PANEL=PASS`（LIVE_SAME、四复选框热应用）。两族 pin：alpha `68fc0c59…` SAME；**beta 因 A16 默认绘制 14 个饰品归因重钉 `b4da48ee…→4dc4f051…`（colors 26937→26990）**，`REPIN=PASS`。DB-3 `.text` 最终 `eee28d30…`，`--pin-only` PASS。HEAD `e9572f61`。`MASTER-TASKLIST` 保持并行会话的编辑一并提交；`PROJECT-STATUS` 待同步。
>
> **仍未做（按优先级）**：
> 1. **已完成（`da7b539e`）**：8 个新门禁 + 剩余 11 个既有门禁全部注册；`verify-all` 43 步、`verify-release` 21 步；**`GATE-REGISTRY=PASS gates=113 registered=54 excluded=59`，未注册为空**；同时修复 registry 的子串匹配 bug（`world-sky3d-fog`/`timeline-hud` 不再误注册短名），自测 6 项。**详细核实与处理顺序见本节第 12 项。**
> 2. D-21 整链：step 13（observer NOT-OBSERVED）、step 28（缺 07-02 录像）仍为具名 SKIP；自 12-01 后未整链复跑；`verify-release 14/14` 未跑（裁决：本批只跑子集）。
> 3. 既有环境/输入红：`quality-audit`（缺 07-02 录像）、`quiet-capture --device`（本机音频）、`map-geometry-lighting`（不在链内；12-03 复核：16 条 FAIL，15/16 与旧二进制一致，8 条陈旧帧/cull 参考 + 8 条缺录像/仪器，无产品回归；先补输入/修仪器再归因重钉，见 `docs/reports/MAP-GEOMETRY-LIGHTING-RECHECK-2026-12-03.md`）。
> 4. A13 局限：只有 `c_spy_arms` 带 holster 序列，其他 arms 模型只有 draw——holster 阶段对多数武器不可见，已在门禁中记录；A15 线宽/颜色/淡出为风格草案，待产品微调；A15 默认 on 已定。
> 5. SET-1 后续：**已完成（`5cc96b28`）**——Reset/Apply/Esc 流程 + Tab/方向键导航（7 个 tabstop 双向循环）、Enter 应用、Esc 丢弃；门禁 `SETTINGS-PANEL=PASS`、5/5 变异红、LIVE_SAME、两族 SAME；A13/A15 复选框在集成后已实时（非占位）。
> 6. M2~M7：M2 clean-matte 默认（等 Phase1-3 全绿+所有者确认）、M3 基线+目视、M4/M5 第二台 Windows（12-05 前）、M6/M7 v0.1.0（12-23~28）。
> 7. `PROJECT-STATUS` 需再同步到今晚的集成状态。

12. **门禁注册收口（2026-12-02 23:56 所有者指示立项，只读核实已完成，待执行）**：
> 8 个"新门禁"实测现状（直读 `docs/GATES-UNREGISTERED.md` 与 `verify-all.sh`/`verify-release.sh`/`verify-fast.sh`，非转述）：
> - **`a8-move-blend-check.sh`、`cosmetics-check.sh` 其实已经登记**——两者都在 `docs/GATES-UNREGISTERED.md` 的排除表里，class=`segmented`，各有记录在案的理由（A8 需要 snakewater 录像+宿主锁跑两次产品；A16/cosmetics 需要重建+四次 snakewater 截帧）。这两个不是遗漏，是刻意排除在日常链之外、留给对应 owner 分段跑的常规状态，**不需要新增动作**，除非所有者想改变它们的分级。
> - **`a11-foot-orientation-check.sh`、`a12-gesture-layer-check.sh`、`viewmodel-switch-check.sh`、`bullet-tracer-check.sh`、`crosshair-check.sh`、`settings-panel-check.sh` 六个才是真正的孤儿**：脚本文件都已在仓库根目录确认存在，但 `grep` 遍历 `docs/GATES-UNREGISTERED.md` 全文零命中、遍历 `verify-all.sh`/`verify-release.sh`/`verify-fast.sh` 全文也零命中——既没被三条链任何一条引用，也没被排除表记录理由。`gate-registry-check.sh` 的规则是"每个 `*-check.sh` 要么在链里、要么在排除表里，否则判孤儿"，这六个现在两头都不占，下次跑 `gate-registry-check.sh` 应该会把它们报出来。
> - **13 个既有未注册门禁**：这个数字来自所有者本机汇报，本会话没有本机执行权限跑 `gate-registry-check.sh` 拿实时清单，无法核实具体是哪 13 个、也不替所有者编造名单。`docs/GATES-UNREGISTERED.md` 当前有 61 条排除记录（segmented 48、external 4、tooling 1、historical 2、out-of-scope 4、blocked 2），这是现有的完整排除表，13 个"未注册"大概率是指这 61 条之外、三条链也未引用的另一批孤儿脚本——需要实际跑一次 `gate-registry-check.sh` 才能拿到准确清单。
> - **处理顺序建议**：先跑 `bash gate-registry-check.sh`（或 `--selftest` 确认探测逻辑本身没坏）拿到权威的孤儿清单，而不是先假设清单内容去写注册代码；六个真孤儿逐一决定"接入某条链"还是"写进 `GATES-UNREGISTERED.md` 并注明 class+理由"——参照同表里 `dynamic-brush-check.sh`（class=`blocked`，因产品/pin未就绪）或 `cosmetics-check.sh`（class=`segmented`，因需要宿主锁+多次重建）的现成写法，不要发明新的 class 名目。

13. **UI 外壳（菜单栏/工具栏/状态栏/玩家面板）补回排期（2026-12-03 01:24 所有者指示，只读核实后立项）**：
> **2026-12-03 14:03 所有者验收标准指示（覆盖本批次 13/14 两项的收尾条件）**：本批（13 UI 外壳 + 14 P4 玩法特效，含新增 S2b 深色主题）做完后，要求交付一个**所有者本人能正常使用、达到 v0.1 发布标准的软件**；**不要求跑 `verify-all`/`verify-release` 等自动化全链门禁**，验收方式是**所有者人眼实测**（导入真实录像、肉眼检查UI外观与玩法特效是否正确）。这条只替换本批次的验收闭环方式（用人眼验收代替自动化门禁判定是否可以视为完成），不改变各子项内部仍应有的基本正确性标准（比如 OFF 态不应该把现有功能跑坏）；`verify-all`/`verify-release` 全链本身仍按 `OWNER-RULING-2026-12-02.md` 第5条裁决延后，不因为这条指示而被取消或忽略，只是本批次收尾不等它们做验收闸门。
> **2026-12-03 01:28 所有者排序指示：本项优先于下方 14 项（P4 玩法特效）执行**——所有者要求先能看到软件UI交互、能导入demo、能看到正确画面，再做 Pyro 粒子和医生治疗束；且本轮**不跑全链验证**，由所有者本人手动测试软件（非 `verify-all`/`verify-release` 自动化门禁）。
> **现状核实（只读，非转述）**：`docs/UI-SHELL-DESIGN-2026-11-22.md`（11-23 定稿）把界面分两种状态共用一个窗口——窗口模式（C，标准菜单栏+工具栏+画面+进度条+状态栏+可收起玩家面板）与全屏模式（A，画面铺满+叠加比分/小地图/击杀信息），并排了 S1-S6 六步分阶段计划。实读代码确认：**只有 S1（全屏切换）落地**——`--fullscreen on`、Alt+Enter/F11 已在 main.cpp 接好；**S2-S6 全部未做**：`CreateMenu`/`AppendMenu` 全仓库零命中（没有菜单栏）、设计文档规划的 `planShellLayout` 函数不存在、`--ui-shell` 开关在 CLI 解析里零命中（连触发开关都没有）、`native/src/ui_strings.cpp`（设计里规划的中文界面字符串表）文件不存在。`main_ui.cpp` 里实际创建的控件仍是 11-22 设计文档之前的老布局——一排散落的 Win32 原生按钮（Open Demo.../Play-Pause/Stop/`< Tick`/`Tick >`/Reverse/Free-fly/To player/Reset view等），未被这份设计替换。**这份 S1-S6 计划此前完整漏在 11-30 清单大审计之外，从未被排入 Phase 1-4 任何一个阶段**，本项是它第一次正式进入 `MASTER-TASKLIST`。
> **排期方案**（沿用原设计文档 §4 的步骤顺序与依赖关系，S1 已完成不再列）：
> - **S2（工具栏+状态栏，窗口模式骨架）**：按设计文档 §1 的 ASCII 布局图，新建 `planShellLayout`（仿 `planUiLayout` 的 DPI 感知布局函数，不改后者，供 `--ui-shell on` 专用），工具栏用 `TOOLBARWINDOW32` 常控件承载现有 Play/Pause/Stop/Tick/Reverse 等按钮（不是重新发明功能，是把散落按钮收进工具栏容器），状态栏用 `STATUSBAR_CLASSW`。`--ui-shell on|off` 新开关默认 `off`（这是全新界面骨架，默认关才能保证不加开关时现状逐字节不变）。
> - **S3（玩家面板，ListView）**：右侧可收起面板，列 RED/BLU 名单，点选 = `--follow` 目标；依赖 S2 先把窗口分区骨架搭出来。
> - **S4（进度条标记）**：Uber开关沿、击杀、书签在进度条上标点，扫描时一次建表；依赖 S2 的进度条控件就位。
> - **S5（全屏叠加层）**：比分/击杀信息/视角读数/D3D播放条+淡出，叠加在全屏模式（A）画面上；依赖 S4 的事件表（复用同一份数据源，不重新扫描）。
> - **S6（`--ui-shell` 翻默认开+旧布局退役）**：S2-S5 门禁写好、跑绿后，把默认值从 `off` 翻 `on`；旧的散落按钮布局保留一个版本供回退，之后再移除。**本步骤走三件套，同 A11/A12/first-person 等既有默认翻转项的先例**：旧布局(off)两族 pin SAME，新布局(on)新钉基线，变异测试破坏菜单/工具栏事件绑定必须红。
> - 中文界面字符串表 `native/src/ui_strings.cpp`（`uiText(UiTextId)`）随 S2 一起建，trace/命令行开关/按键名/ini键名继续保持英文不翻译（沿用项目既有的硬规则）。
> **排期顺序**：S2→S3/S4（可并行，互不依赖）→S5（依赖S4）→S6（收尾，依赖S2-S5全部完成）。本项不阻塞当前 M2-M7 发布线任何一个节点——是否在 v0.1 前后完成由所有者另行决定，这里只是把计划拉回可追踪状态，不代表立即开工。
> **2026-12-03 13:55 所有者指出的真实缺口（本项之前的疏漏，现补上）**：所有者反馈刚打包测试的 v0.1.0 便携版菜单栏/工具栏是系统默认白色外观，和此前讨论的深色 TF2 风格预览不符。**只读核实结论**：深色视觉主题从未被写进本条目的实现范围——S2-S6 原文只规定了结构功能（菜单/工具栏/状态栏/面板用标准 Win32 控件），完全没提颜色；连 `UI-SHELL-DESIGN-2026-11-22.md` 本身也只在 §9.1（启动窗口部分）提过一句“棕黑底色、TF2 Build 字体”，没有具体数值，也不覆盖菜单栏主体。真正带具体色值的方案只存在于当时做的 HTML 预览稿（`TF2_Native_第三版界面.html`），从未转化为代码实现任务——这是任务定义的疏漏，不是实现方按错了需求。现予补充：
> - **S2b（新增，依赖 S2 结构完成）：深色主题实现**。已读取 `TF2_Native_第三版界面.html` 的真实色值：棕黑三层 `#1E1A18`/`#28231F`/`#322C28`、红队 `#B8383B`、蓝队 `#5885A2`、异常红 `#FF5544`、提示黄 `#D9873F`、正常绿 `#8FC25B`。标准 Win32 菜单栏/工具栏/状态栏默认不支持换色，需要走 owner-draw（`WM_MEASUREITEM`/`WM_DRAWITEM` 处理菜单项，工具栏发 `TBSTYLE_CUSTOMERASE`/`NM_CUSTOMDRAW` 自绘按钮，状态栏同样处理 `NM_CUSTOMDRAW`）或者窗口整体用 `DWMWA_USE_IMMERSIVE_DARK_MODE`（仅处理非客户区标题栏变暗，不解决菜单项本身的颜色）；菜单项自绘是主要工作量，工具栏/状态栏相对简单。字体仍用系统默认（TF2 Build/Secondary 字体授权问题见 §9.1 原文“运行时从用户TF2目录读取，不放进仓库”，字体渲染本身属于 S2b 子任务，不单独立项）。
> - **验收**：OFF 态（`--ui-shell off` 或未到 S6 翻默认前）不受影响；ON 态截屏应观察到菜单栏/工具栏/状态栏背景色匹配上述三层棕黑色值，红蓝队标识元素使用对应队伍色，不再是系统白色默认外观。

> **BUG-UI-2（2026-12-03 16:45 所有者实测截图发现，已读代码确认根因，待修复）**：所有者打包测试 v0.1.0 便携版（`tf2_demo_native.exe`，4,116,480 字节，15:44 编译）截图显示：①旧版 "Open Demo.../Cancel/**Import**/Play-Pause/Stop/< Tick/Tick >/Reverse" 一排散落按钮与新菜单栏/HP/RED/BLU 信息行重叠显示在同一窗口（"Import" 按钮悬浮压在队伍比分行上）；②导入 demo 后状态栏显示 `tick 0/95502`、`cp_process_f12`（说明 demo 已解析，不是完全无反应），但 3D 场景区域纯白无任何几何体渲染（白屏）。
> **根因（①已读代码确认；②无法在此确认，标 UNVERIFIED）**：
> ① `main.cpp:4533` 无条件调用 `createNativeUiControls(window, processInstance)`（`main_ui.cpp:397-442`），该函数创建的正是这套 11-22 设计之前的旧版散落按钮（`g_uiOpen`/`g_uiCancel`/`g_uiConfirm`="Import"/`g_uiPlay`/`g_uiStop`/`g_uiBack`/`g_uiForward`/`g_uiReverse` 等，硬编码旧坐标）。`--ui-shell on` 成为默认后（`main.cpp:14688` `initializeUiShell`），新 chrome（菜单栏/工具栏/状态栏/玩家面板）被创建并显示，但`ui_shell.cpp`里仅有的 `ShowWindow` 调用（:903/:919/:936）只管新建的工具栏/状态栏/玩家面板三个控件，**没有任何代码隐藏或销毁旧版按钮**——两套 UI 同时画在同一窗口上。这与本任务清单 S6 自己写的"旧的散落按钮布局保留一个版本供回退"的设计意图矛盾：意图是旧布局应随 `--ui-shell on` 默认而不可见、只在 `--ui-shell off` 时才回退显示，但代码没做这一步切换，等于 S6 的"旧布局退役"只做了一半（新建了 shell，没收起旧控件）。
> ② 白屏现象本会话无法实机复现确认根因——没有执行权限运行 exe 或抓运行期 trace/日志。有一条相关线索但不足以定论：`docs/reports/MAP-GEOMETRY-LIGHTING-RECHECK-2026-12-03.md` 记录过 `map-geometry-lighting-check.sh` 16 条 FAIL 与旧二进制一致、8 条是"陈旧帧/cull 参考"问题，但那是针对既有门禁录像的诊断，不等同于"全新 release 包、全新地图首次加载"场景，不能照搬为这次白屏的解释；也可能是渲染管线对这个特定 release 构建（CRT 静态链接、着色器内嵌）的某个初始化步骤失败但吞掉了错误。**标 UNVERIFIED，需所有者本机跑一次带 `--trace` 或类似详细日志的版本，把输出贴回才能定位。**
> **影响范围**：①是 UI 外壳 S6"旧布局退役"步骤缺失，不是测试代码残留，也不是新 bug——从 `--ui-shell` 默认翻转那一刻起就该出现，只是此前都是用命令行测，没人用打包好的便携版实际点开看过;②严重阻断，用户导入 demo 后拿不到任何画面，v0.1 验收标准（"所有者本人能正常使用"）不满足。
> **修复方向（①）**：在 `main.cpp:14688` 的 `if (tf2::native::main_internal::g_cliUiShell) { ... }` 块里，初始化 UI shell 成功后对 `createNativeUiControls` 创建的全部旧控件句柄调用 `ShowWindow(handle, SW_HIDE)`；并在 `g_cliUiShell` 为 `false`（即 `--ui-shell off`）路径上确保旧控件保持可见（回归基线不能破）。涉及文件 `main.cpp`、`main_ui.cpp`（可能需要新导出一个 `hideLegacyUiControls()`/`showLegacyUiControls(bool)` 函数，比在 main.cpp 里枚举每个句柄更不容易漏）。F 落刀。
> **修复方向（②）**：所有者本机跑 `tf2_demo_native.exe --tf-root <TF2目录> --demo <该cp_process_f12录像路径> --trace all`（或查 `--help` 确认实际 trace 开关名）附带这次复现用的 demo 文件路径，把完整 stdout/stderr 贴回；如果没有现成的详细 trace 开关，先确认这个 release 包是不是漏链了某个着色器/资源（4,116,480 字节比之前记录的集成构建小很多，需要核实是否资源裁剪出了问题，但这也是推测，需实测验证不能当结论）。
> **三件套**：①修复后 `--ui-shell off` 回归基线逐字节不变；②`--ui-shell on`（新默认）截屏应只看到新 chrome，无任何旧按钮残留，白屏问题解决后能看到正常渲染画面；③变异测试破坏隐藏调用条件必须让门禁红；`ui-shell-check.sh` 需要补一条断言专门检查旧控件在 on 态下不可见。

14. **P4 玩法特效（治疗束/火焰/Uber/暴击/第一人称发光）默认翻转为 on（2026-12-03 00:46 所有者指示，走三件套重钉）**：
> **2026-12-03 01:28 所有者排序指示：本项延后到 13 项（UI 外壳）之后执行**；本轮不跑全链验证，由所有者本人手动测试，三件套重钉/门禁注册等自动化验证步骤保留原计划，待所有者安排时再执行。
> **现状核实（只读，非转述）**：功能本身早在 11-22（P4 批次）就已完整落地，不是待开发项——`native/include/gameplay_effects.h`+`.cpp` 提供纯函数 `readGameplayFx`/`buildGameplayFxDrawList`（不含任何 D3D 类型，可脱离设备用 `temp_effect_probe --gameplay-fx` 自测），`main.cpp` 三处消费点（身体着色、特效列表、第一人称发光）均已接好，渲染器有独立的 `drawGameplayFxPass`（不占叠加层 pass 序号，自己的着色器）。医疗枪治疗束读 `CWeaponMedigun.m_bHealing/m_hHealingTarget`（二次曲线沿视线弯到伤者胸口）；Pyro 火焰读 `CTFFlameThrower.m_iWeaponState`（1/2=喷火，3=气爆）+`m_bCritFire`（56个软粒子，蓝白芯→黄→橙→暗红，暴击偏队伍色35%，气爆为三圈半透明气团）；另有 Uber 队伍金属色、Kritzkrieg 锯齿电弧、第一人称发光。
> **真实问题（2026-12-03 00:37 核实发现）**：① `main_cli.h:158` `g_cliGameplayFx` 默认 `false`，不加 `--gameplay-fx on` 平时看不到；② **门禁空白**——遍历 `docs/GATES-UNREGISTERED.md` 与三条链入口脚本（`verify-all.sh`/`verify-release.sh`/`verify-fast.sh`）全部零命中，只有一个自测探针编译产物（`temp_effect_probe.exe`）而没有任何 `*-check.sh` 包装它接入门禁体系——这是任务清单此前完全没有记录过的缺口，不是遗漏登记，是从未登记。
> **执行步骤**：
> 1. `main_cli.h:158` 把 `g_cliGameplayFx` 默认值 `false`→`true`（同 A11/A12/first-person 三项默认翻转的改法，仅改默认值，不改参数解析逻辑）；`--gameplay-fx-parts` 默认保持全开（`kGameplayFxPartAll`）、`--gameplay-fx-uber-source` 默认保持 `medigun`，这两个子开关不在本次翻转范围内。
> 2. **新建 `gameplay-fx-check.sh`**（当前完全不存在，需从零写，不是改既有脚本）：参照 `cosmetics-check.sh`/`a16-main-cpp-wiring.patch` 的结构——OFF 态两族 pin 必须与现状逐字节 SAME（翻转前的默认行为是 off，这部分历史像素包袱必须保住）；ON 态需要含医生+Pyro 交战的录像（bagel 或 pl_upward 的 POV 均已验证含该场景，见 `README-P4.md` §3 普查结果）截帧，断言治疗束/火焰像素确实出现；变异测试破坏 `m_bHealing`/`m_iWeaponState` 读取或 `drawGameplayFxPass` 调用条件必须让门禁红。
> 3. **新基线重钉**：翻转后默认态变成 ON，这是新默认行为，两族 pin 需要新钉（同 A16 饰品开关翻转时 beta 因默认绘制饰品而重钉的先例，`b4da48ee…→4dc4f051…`）；OFF 态（现在要显式传 `--gameplay-fx off` 才能达到）保留旧 pin 作为回归基线。
> 4. **门禁注册**：新脚本写好后一并注册进 `verify-all.sh`（或按 `docs/GATES-UNREGISTERED.md` 的 class 体系记为 `segmented`，需要战斗录像+宿主锁，理由对齐 `cosmetics-check.sh` 的记法），不要翻转完默认值却仍让这个功能继续零门禁覆盖。
> 5. 三件套齐备（OFF SAME + ON 真实触发 PASS + 变异红）后才能把本项标 CLOSED，缺一不可。

15. **文档治理收口（2026-12-03 14:20 所有者指示立项，源自 `PROJECT-OPTIMIZATION-REVIEW-2026-12-02.md` 第2条，只读复查发现，非 bug）**：
   - **现状核实（2026-12-03 二次核实，比 12-02 17:23 写复查时无变化）**：`D:/TF2_Native_Delivery/handoff/MASTER-TASKLIST.md`（135,186 字节）与 `handoff/PROJECT-STATUS-2026-11-30.md`（11,312 字节）仍原样留在 `handoff/`，mtime 均为 2026-11-30 17:3x，即「应废止」裁定给出之后从未被动过；`MASTER-TASKLIST.md` §0.1 的硬规则本身已经写着「严禁从仓库外 `handoff/` 拷旧文件覆盖主库」，但没人执行删除动作本身。`t117-merge/docs/` 根目录约 198 个文件、`docs/reports/` 下现有 93 个文件（12-02 复查时为 90，`PROJECT-OPTIMIZATION-REVIEW-2026-12-02.md`/`MAP-GEOMETRY-LIGHTING-RECHECK-2026-12-03.md` 等新报告仍在继续堆积）。
   - **范围（只处理文档，不改代码、不改门禁）**：
     1. 删除（不是重写、不是移动留痕）`D:/TF2_Native_Delivery/handoff/MASTER-TASKLIST.md` 与 `handoff/PROJECT-STATUS-2026-11-30.md` 这两个已被点名废止的双写文件；删前确认 `handoff/` 下没有任何脚本或文档引用这两个路径（先 `ripgrep` 全仓库+`_shared/`+`TF2_Native_Delivery` 搜文件名字符串）。
     2. 在 `docs/reports/` 下新建 `archive/` 子目录，把已经被 `MASTER-TASKLIST.md` 吸收、且超过一定天数（建议 7 天）的状态报告搬进去——候选：`CURRENT-BLOCKERS-2026-11-29.md`、`ISSUES-AND-PLANS-2026-11-29.md`、`PHASE2-3-APPROVED-SCOPE-2026-12-01.md`、`PHASE2-SCOPE-RULINGS-2026-12-01-1519.md` 等「本轮状态入口」类文档；**裁决文档类（`OWNER-RULING-*`、`*-REOPEN-RULING-*`、`*-APPROVED-*`）不挪**，它们是可追溯的决策记录，不是过时状态快照，归档标准是「被吸收的状态汇总」而非「旧」。
     3. 搬移前逐个核对 `MASTER-TASKLIST.md` 和 `OWNER-RULING-2026-12-02.md` 里有没有引用候选文件的路径（这几份文档互相引用很密集），搬移后用 `ripgrep` 复查一次零残留死链接。
     4. 归档动作本身不需要三件套（纯文档移动，不触碰 `native/`、不触碰门禁脚本），但完成后在本条下补「完成记录」写清移动了哪些文件、删除了哪些文件、确认过哪些引用点。
   - **不在本项范围内**：`tools/lockrun.sh` 双实现合并（复查第1条）、`gate-lib.sh` 推广（复查第4条）、GPL 合规扫描工具（复查第7条）——这些是所有者后续另行决定是否立项的独立项，不要在本项顺手做掉。

16. **启动窗口→分析→工作区（设计文档第9节）从未排期，且与 UI 外壳 S1-S6 方案互斥（2026-12-03 17:00 所有者指出"启动窗口和工作区也没做出来"，只读核实后立项，待所有者裁决）**：
   - **现状核实**：`docs/UI-SHELL-DESIGN-2026-11-22.md` 第9节（11-23 定稿）完整规划了「启动窗口（约940×640，拖入/打开.dem、最近打开列表、分析结果异常列表）→ 点异常跳进工作区 → 工作区（顶部比分、右侧玩家面板+异常列表、底部五条轨道：视角转速曲线/按局时间轴/在场条/异常轨道/逐tick条）→ 逐条复查」完整流程。**数据层已落地**：`native/src/demo_motion_detect.cpp`（卡顿/瞬移/急转检测）、`native/src/demo_match_timeline.cpp`+`native/include/demo_match_timeline.h`（按局时间轴数据）、`native/src/timeline_hud.cpp`+`native/include/timeline_hud.h`（时间轴绘制层）均已实现并接入产品。**但启动窗口本体从未实现**：全仓库搜索 `Direct2D`/`D2D1` 零命中，产品启动后直接进入的是 `main_ui.cpp` 里那套 11-22 之前的老对话框（`createNativeUiControls`，"Open Demo.../Cancel/Import/Play-Pause..."散落按钮），不是设计文档规划的940×640自绘启动窗口；没有"最近打开"列表、没有分析结果异常列表、没有点击跳转。这份设计从11-23定稿至今，和此前发现的 UI 外壳 S1-S6 一样，**完整漏在 11-30 清单大审计之外，从未被排入 Phase 1-4 任何一个阶段**，本项是它第一次正式进入 `MASTER-TASKLIST`。
   - **真正的问题：第9节原文与 S1-S6 方案互相排斥，不是互补关系**。第9节原文结尾明确写：「启动窗口和工作区的 TF2 外观（棕黑底色、TF2 Build/TF2 Secondary 字体）……需要自绘 UI（Direct2D + DirectWrite），**这部分取代 §1 的 Win32 菜单方案**」。也就是这份设计文档自己的意图是用 Direct2D 自绘界面**整体替换**掉标准 Win32 菜单栏/工具栏/状态栏方案——而 2026-12-03 11:57 刚合入 `task/merge-all` 的 S1-S6（`task/ui-s2`→`task/ui-s6`）走的正是被要求替换掉的那条 Win32 路线，且已经默认开启（`g_cliUiShell` 默认 `true`）。两条路线互斥：不可能同时「用 Win32 菜单栏+工具栏+状态栏」又「用 Direct2D 自绘整个窗口外观」。这个冲突从 11-23 写下那句话起就存在，但从未被任何任务条目处理——S1-S6 批次开工时没人翻到第9节，第9节写下时 S1-S6 还不存在。
   - **已做的事（只读，不改产品）**：三份当时做的 HTML 交互预览稿原先只存在于对话工作区（会话外不可见，交接的智能体/人工看不到），现已存入仓库 `docs/design-previews/`（`09-1-startup-window.html` 启动窗口、`09-2-anomaly-jump-to-workspace.html` 点异常跳转工作区、`09-3-workspace-review-walkthrough.html` 逐条复查+三条底部轨道样式），供后续任何智能体直接打开查看，不需要重新口述设计。见该目录 `README.md`。
   - **所有者需要裁决（排入"待拍板"而非直接执行）**：
     1. **路线选择**——二选一，不能都要：
        - **方案甲：保留 S1-S6（Win32），废弃第9节的 Direct2D 自绘设想**。代价：第9节里"启动窗口/工作区"的 TF2 风格外观（棕黑底色、TF2 字体）需要重新设计成能在标准 Win32 控件上实现的版本（类似已经做的 S2b owner-draw 深色主题思路），而不是整窗口自绘；三份预览稿里的视觉细节需要重新评估哪些能在 Win32 控件体系下复刻。
        - **方案乙：按第9节执行，用 Direct2D 自绘启动窗口与工作区，回退/废弃已合入的 S1-S6 Win32 方案**。代价：S1-S6 五个子分支（`task/ui-s2`~`task/ui-s6`）、`ui_shell.cpp`/`ui_shell.h`、相关门禁（`ui-shell-check.sh`）全部作废或改向，是已完成工作量的报废，且需要重新从零实现自绘窗口（标题栏、控件、分析扫描流程）。
        - **方案丙（折中，未经所有者确认，仅供参考）**：S1-S6 的菜单栏/工具栏/状态栏继续服务"播放器工作区"内的操作；启动阶段（选择/分析 .dem）单独用一个轻量 Direct2D 欢迎窗口，两者衔接而非互斥——但这需要重新核实第9节"取代§1"那句话是否还适用，相当于否定设计文档原意，所有者需要明确认可才能走这条路。
     2. **若选方案甲或丙**：异常检测的数据层（`demo_motion_detect.cpp`/`demo_match_timeline.cpp`）已经就位，缺的只是 UI 呈现层——异常列表、点击跳转、工作区五条底部轨道（视角转速/在场条/逐tick条三条尚未接 UI，仅时间轴+异常轨道已接）需要排期实现，用 Win32/owner-draw 方式还是维持原定的部分自绘（如轨道这类图形密集区域本就更适合自绘，不冲突"外壳用Win32"的决定）需要所有者一并确认。
     3. **若选方案乙**：需要先给出 S1-S6 回退/报废的具体执行计划（哪些提交revert、哪些门禁脚本删除或改写），不能一句话移除——`task/merge-all` 已经是12-03 11:57集成过的状态，F 需要重新梳理依赖关系。
   - **本项不自动触发任何代码改动**，等所有者裁决路线后再拆解为具体实现任务单。

> **2026-12-03 17:03 所有者裁决：选方案乙——按第9节/预览稿执行，Direct2D 自绘启动窗口与工作区；S1-S6 Win32 外壳方案废弃**。所有者原话"我要的UI设计和你的预览版一样"，即以 `docs/design-previews/09-1/09-2/09-3` 三份预览稿与 `docs/UI-SHELL-DESIGN-2026-11-22.md` 第9节为准，不是上面列的方案甲（保留Win32）或丙（折中）。
> **后续执行步骤（待排期，本次仅记录裁决，不直接动代码）**：
> 1. **S1-S6 回退范围核实（只读任务，先于任何改动）**：列出 `task/ui-s2`→`task/ui-s6` 五个子分支的合入提交（`276d2159`→`7991f1a0`、`bd9f2617`→`6358eccc`、`4b691a2e`→`fccc304c`、`9de32e3d`→`9e383448`、`5babd084`→`d15afbe3`，均已在 `44f4d1aa` 集成），以及 `ui_shell.cpp`/`ui_shell.h`/`ui_strings.cpp`、`ui-shell-check.sh` 门禁的完整文件清单；确认哪些产物（如 S1 全屏切换、S4 的 `demo_match_timeline`/时间轴数据层）是第9节自绘方案仍要复用的，不属于"要回退"的范围——**数据层不动，只回退/废弃 Win32 呈现层**。
> 2. **`g_cliUiShell` 默认值与接线点**：`main.cpp:14688` 的 `if (g_cliUiShell) { initializeUiShell(...) }` 整块在新方案下不再是默认路径；是直接删除调用还是保留开关供回退期对照，由 F 评估后决定，需要保留至少一次可验证的"回退前最终状态"记录（如 tag 或分支）以防裁决后续有变。
> 3. **BUG-UI-2（本清单第13项，旧按钮与新菜单重叠、白屏）随本次裁决自然消解**：该 bug 的根因是 Win32 旧控件与 S2-S6 新 chrome 并存未隐藏；若 S1-S6 整体废弃，不需要再单独修"隐藏旧控件"这一步，但 `main.cpp:4533` 的 `createNativeUiControls` 本身（真正的旧版"Open Demo.../Import"等按钮）在自绘方案下也要同步废弃或仅保留为开发期调试入口，不能让它在新窗口里继续创建和显示。白屏（②）的根因此前标 `UNVERIFIED`，自绘重做后需要重新验证是否还存在，不能假定随 UI 重做自动解决。
> 4. **实现顺序建议**（仿第9节 §9.4 原定顺序，结合已完成的数据层重新排）：
>    - 第一步：Direct2D/DirectWrite 渲染基础设施——新窗口类/消息循环是否复用现有 `wWinMain`、还是新开一个独立启动窗口进程/窗口再切换到现有播放窗口，需要先出设计文档（参照 G0 系列"先设计再动"的先例），**不要直接在 main.cpp 里改**。
>    - 第二步：启动窗口（09-1）——拖入/打开.dem、最近打开列表（`ui.ini` 的 `recentDemo0..7`）、分析扫描（复用已有的 `--analysis-scan`/`demo_motion_detect`/`demo_match_timeline`，数据层已就位只需接 UI）、异常列表渲染。
>    - 第三步：点异常跳转工作区（09-2）——复用现有的 tick 跳转机制（`g_nativeUi`/`playback_state`），接自绘列表的点击事件。
>    - 第四步：工作区五条底部轨道——时间轴与异常轨道的**数据+部分绘制层已落地**（`timeline_hud.cpp`），视角转速曲线、在场条、逐tick条三条仍缺 UI；09-3 预览稿的视觉样式是这步的参照。
>    - 第五步：逐条复查流程（09-3）——0.25×慢放→倒数3-2-1→停留1秒→1×播放2秒的播放速率控制状态机，新建小文件（仿 `animation_gesture.h`/`viewmodel_switch.h` 的独立小文件模式）。
> 5. **三件套适用性**：这是 UI 呈现层重做，不是渲染世界几何/光照的功能开关，像素级 OFF/ON pin 对比意义有限（没有"OFF态"概念——新窗口就是唯一入口）；验收方式参照本清单第13项已定的"所有者人眼实测"（而非 verify-all 像素断言），但仍需保证：①不破坏现有播放/相机/HUD 等已验收功能的底层调用；②变异测试（如破坏 recentDemo 读取或异常列表数据绑定）必须让相关门禁红；③新窗口自身需要至少一个自检脚本（参照 `native_ui_probe.exe --self-test` 的模式）证明基本渲染不崩溃。
> 6. **工作量提示（供排期参考，非所有者已确认的估算）**：这是从零实现一套 Direct2D 窗口与控件体系，并行废弃掉刚合入的五个 S1-S6 分支的工作量，不是小改动；建议所有者在正式派工前，先让一个只读子智能体核实"数据层到底多少可以直接复用、UI层到底要新写多少"给出更准的工时估算，而不是直接按当前列的五步开工。

> - **删除（仓库外，非 git；删前记录 size/sha256/mtime）**：
>   - `D:/TF2_Native_Delivery/handoff/MASTER-TASKLIST.md`：size=135186，sha256=`612686b6f6b3525f219384da8c28a3d847bf6fd752d97b5fa377cf08dd15775a`，mtime=2026-11-30 17:39:17 +0800。
>   - `D:/TF2_Native_Delivery/handoff/PROJECT-STATUS-2026-11-30.md`：size=11312，sha256=`3c6a914616387e530cf99929f5ea82606b73ac55b1174632a16805e755db2309`，mtime=2026-11-30 17:35:33 +0800。
> - **移动（git mv → `docs/reports/archive/`）**：`CURRENT-BLOCKERS-2026-11-29.md`、`ISSUES-AND-PLANS-2026-11-29.md`、`PHASE2-SCOPE-RULINGS-2026-12-01-1519.md`。`PHASE2-3-APPROVED-SCOPE-2026-12-01.md` 在基线不存在，未移动；`OWNER-RULING-*`/`*-REOPEN-RULING-*`/`*-APPROVED-*` 决策记录一律未动。
> - **引用检查（删除前）**：无任何 live `.sh/.py/.bat/.cmd/.ps1` 引用两个待删 handoff 文件；命中均为历史文档：
>   - 仓库内：`docs/DEFECT-REGISTER-MASTER-2026-11-14.md:82`、`docs/PROJECT-STATUS-2026-11-30.md:130`、`docs/reports/MASTER-TASKLIST.md:3/:99`（均为“已废止/历史快照”陈述）。
>   - 仓库外 `D:/TF2_Native_Delivery`：`handoff/MASTER-TASKLIST.md`（自引用）、`handoff/PROJECT-STATUS-2026-11-30.md`（自引用）、`handoff/2026-11-27/C-D84-MECHANISM.md`、`handoff/2026-11-28/D84-7-CLOSEOUT-RUNBOOK.md`、`handoff/2026-11-28/D84-7-PIN-INVENTORY.md`、`handoff/2026-11-28/MAIN-CPP-LINE-ACCOUNTING.md`、`handoff/2026-11-28/V01-GAP-ROLLUP.md`、`handoff/HANDOFF-COMPLETE-20261127.md`、`handoff/archive/HANDOFF-COMPLETE-20261127.md`、`handoff/archive/HANDOFF-COMPLETE-20261127-manager-draft.md`（均为历史回执）。
>   - `_shared`：`/d/TF2_Native_Worktrees/_shared/lt2-wip-ref/native_renderer.h:2272` 注释引用仓库内主清单，不涉及 handoff 路径。
> - **引用更新**：`docs/G0-1-DESIGN.md:251` 的 `CURRENT-BLOCKERS-2026-11-29.md` 路径已改为 `docs/reports/archive/CURRENT-BLOCKERS-2026-11-29.md`。`MASTER-TASKLIST.md` 与 `OWNER-RULING-2026-12-02.md`（本基线无此文件；检查了 `t117-merge` 旁支副本）对四个移动文件均无引用。
> - **零死链复核**：全仓库 re-grep 四个移动文件名，仓库内唯一引用为 `docs/G0-1-DESIGN.md`（已改）；`docs/PROJECT-STATUS-2026-11-30.md:99/:134` 指向 `D:/TF2_Native_Delivery/handoff/2026-11-28/CURRENT-BLOCKERS-2026-11-29.md`（仍存在，非本次移动对象，未改）。无 live script 引用已删文件。

> **2026-12-03 18:40 执行记录（F）**：
> - **家族 pin 规则修正**：`repin-two-families.sh` 与 a8/a11/a12/lt-clean-matte 门禁统一加 `--ui-shell off`。原因：Win32 外壳使客户区少 20px，复现帧 1264×661（登记 681），pin 门禁误红；复跑 alpha `68fc0c59…`/beta `4dc4f051…` SAME（colors 29295/26990），A11 门禁复跑 PASS。
> - **发布级缺陷修复（`79566e21`）**：饰品默认开使实体网格表 96 满（player 44 / weapon 43 / overlay 9），新网格拒绝把 `lastError_` 写成 `E_OUTOFMEMORY`，设备错误策略在首帧前 `exit 3`。改为独立 `lastRefusal_`（缓存上限，非设备故障），计数器与 trace 保留；A11 复跑 `foot rows=2369` PASS，容量拒绝不再退出。
> - **D2D 方案乙进度**：七项决策已记录（`f5bf50c5`）；Direct2D 基础设施 + 940×640 启动窗口已合入（`0dbdd18f`/`9ed7658b`），`--ui-shell-d2d on` 默认关（legacy/采集路径不变），`d2d_shell_probe --self-test` 174 项与 smoke PASS，截屏 `D:\tmp-d2d-evidence\d2d-startup.png`。
> - **性能设计稿**：`PERFORMANCE-OPTIMIZATION-DESIGN-2026-12-03.md` 与 `SNAPSHOT-MODEL-DESIGN-2026-12-03.md` 已入库；三组 per-tick 写入分支（`task/perf-hud`/`perf-entity`/`perf-pose`）已提交但**未完成验证，不合并**。
> - **新增约束（2026-12-03 所有者指示，待实现）**：**启动器（D2D Startup）阶段不支持全屏**——F11/Alt+Enter 在启动态必须忽略，不进入全屏；全屏只允许在工作区/播放态（S1）。当前实现尚未拦截，列为下一次实现项（`ui_d2d.cpp` 的 `ShellStage::Startup` 分支 + `main.cpp` 全屏快捷键路由）。
> - **停工记录（2026-12-03）**：所有者指示停工；工作区五轨代理与第二轮性能审计代理已停止，均未产生未提交的产品代码（工作区代理尚未提交）。
> - **D2D 启动/工作区缺陷修复（2026-12-03 晚，`3240931a`）**：
>   1. 启动器开档改为**重启进入已验证的 `--demo` 路径**（原地开会话只绑定传输、世界仍是启动时地图，导致 tick 走画面不动、无武器）。
>   2. 异常行 tick 由服务器 tick 换算为播放 tick（`firstDataNetTick-firstDataEntryTick`），修复点击一律被钳到 endTick。
>   3. D2D 模式下每帧关闭旧 D3D HUD——左上角 TIME/RED/BLU/NAME 残留消失；工作区由 D2D chrome 接管。
>   4. 启动器阶段拒绝 F11/Alt+Enter/菜单全屏；全屏仅工作区/播放态。
>   5. 默认主音量 25%（已有 ui.ini 尊重用户值）。
>   6. D2D EndDraw 失败会记录（不再只处理 RECREATE_TARGET）；`TF2_D2D_AUTO_DEMO/AUTO_ROW` 为仅环境变量测试钩子。
>   - 验证：单进程 trace `seek=1050/2710 applied, sceneTick 递增, drawable=1`；启动面板/工作区顶栏 PrintWindow 正常；HUD 文本不再出现。
>   - 注意：PrintWindow 对 flip-model D3D 世界区域返回陈旧帧，不能用它判断是否冻结；以 trace 的 sceneTick/drawable 为准。
> - **D2D 启动/工作区实测缺陷（2026-12-03 所有者人眼，待开工修复，按优先级）**：
>   1. **P0 画面不随 tick 更新**：tick 在走、声音正常，但人物/场景不动。怀疑 D2D Workspace 阶段只做 D2D 合成，world/entity/pose 更新被跳过或只在前一帧应用；也可能是点击跳转后 `applyPlaybackRequest` 只改了 tick 没驱动场景同步。验证：同一 demo 在 Workspace 下间隔 64 tick 抓两帧，SHA 必须不同且实体位置移动；若相同即坐实"只画一次"。
>   2. **P0 手上无武器**：第一人称默认开，但 Workspace/播放态看不到 viewmodel。需确认该路径是否跳过 viewmodel 绘制（vs 观战视角本就没有武器——若属后者需在 UI 说明并用 POV demo 复核）。验证：同一 tick `--hidden-window` 采集帧与 D2D 窗口帧对比 viewmodel 区域像素。
>   3. **P1 左上角残留文字**：启动态/摘要的文字未清屏或 HUD 文本图集未重置，进入 Workspace 后仍残留。修法：每帧整窗清底色（已在 startup 有，Workspace 需同样），阶段切换时重置 HUD 文本图集/缓存与脏键，D2D 文本按帧重排。
>   4. **P1 启动器阶段禁全屏**（前条已记录）：Startup 态忽略 F11/Alt+Enter；全屏只允许 Workspace/播放态。
>   - **验证与回归**：为 1–3 增加 D2D 播放冒烟（两帧差异 + viewmodel 像素 + 无残留文字），并保留 legacy/采集路径不变、两族 pin SAME；全部修完后重打最终便携包。
>   - **开工条件**：所有者说开工后再动代码（当前仅记录）。

> **2026-12-07 性能优化批次执行结果（只读核实，详细清单见 `docs/reports/PERF-OPTIMIZATION-EXECUTION-CHECKLIST-2026-12-07.md`）**：所有者本机按该执行清单做完 P0-1/P0-2/P0-3/P1-1 四项，汇报的改动点逐一核实源码均真实存在（非转述）：`main.cpp` 新增 `prepareAttachMeshPayload`/`commitAttachMeshPayload`/`AsyncAttachCoordinator`（CPU 准备与主线程提交拆分 + 按可见性异步优先队列）；`main_viewmodel.cpp` 的 `ObservedViewModelCache::remember` 缓存预算确认为 `96 MiB`/`36` 项上限（原 `40 MiB`/`24` 项）、预热候选上限 `prewarmPaths_` 确认为 `24`（原 `16`）；`entity_transform_track.cpp` 的 `kEntityTransformReserveStep=65536` 批量 reserve 确认存在；`demo_header_entity.cpp` 的 `instanceBaselines` 解码缓存、`SendPropSchema::fullName` 预计算、`FILE_ATTRIBUTE_TEMPORARY` 均确认存在；`demo_tick_audit.cpp` 的 `classMaskCache_` 扁平数组缓存确认存在；`demo_header.cpp` 的 `TF2_SCAN_PROFILE` 环境变量钩子确认存在；`tools/frame-timing-probe.sh`/`frame_timing_report.py`/`frame_timing_run.ps1` 三个新探针工具确认存在；`leaf_ambient_table.h`、`entity_interp_view.cpp`、`entity-property-lookup-check.sh` 等 Batch 1/A7 相关文件确认存在。**实测数字（冷/热三次重复、三份不同体量 demo 的分段计时、门禁 PASS 清单）本会话无法复现验证（无命令执行权限），按所有者本机实测记录采信，未发现任何一项与源码矛盾**。
> - **main.cpp 行数变化**：核实时点 23,553 行（11-22 基线 17,578 → 12-02 20,454/21,084 → 12-07 本次执行清单写时 22,974 → 现在 23,553），**本批性能工作本身又让 main.cpp 净增约 580 行**（`AsyncAttachCoordinator` 结构体、新 trace 埋点等直接写入 main.cpp，而不是像 G0 系列那样搬进独立 TU）。与本清单第2节审计长期标注的"main.cpp 持续变大"是同一个问题，这次性能优化虽然必要且收益明确，但没有选择"先出小文件再接线"的模式（P0-2 的 `prepareAttachMeshPayload` 本可以仿 `viewmodel_switch.h` 放进独立头文件），建议下次同类工作预留这一步。
> - **工作树清点**：`t106-perf-hud`/`t107-perf-entity`/`t108-perf-pose` 三棵 2026-12-03 停工遗留的工作树，截至本次核实仍原样留在 `D:/TF2_Native_Worktrees/` 下未被处置（既未合并也未删除）；`D:/TF2_Native_Worktrees/` 下工作树总数现为 23 棵（`t100`–`t112` 共13棵 + `t44`/`t70`/`t71`/`t93`–`t99` 共7棵 + `t117-merge`），与 12-02/12-07 两次优化复查都提到的"工作树膨胀需定期清理"是同一个反复出现的问题。
> - **建议**：
>   1. 所有者原提交计划（清理临时剖析开关后按主题拆 5 个干净提交）合理，照做；`TF2_SCAN_PROFILE` 建议保留（成本低、调试价值高），不建议移除。
>   2. 合入前先核对本地 `task/merge-all` 与 `origin` 的领先/落后关系（所有者称已逐提交核对 origin 无遗漏代码，本会话无 git 权限核实这一条，标 `UNVERIFIED`，建议合入前再跑一次 `git fetch` + `git log --oneline origin/task/merge-all..HEAD` 和反向各一次留证据）。
>   3. `t106-perf-hud`/`t107-perf-entity`/`t108-perf-pose` 三棵遗留工作树：先核实其改动是否已被本轮 Batch 1/A7 覆盖（被覆盖则删除，未覆盖则说明原因后排期），不要让它们继续无主放着。
>   4. `snakewater` 剩余约 22 秒启动耗时里 `entityHistoryCheckpoints` 2048 槽全表深拷贝（`ckptCopy`）与磁盘临时归档占约一半，所有者已提出"按需 CoW 快照或异步落盘"方向，排入 v0.2 或本轮收尾后的下一个性能批次，不是本轮必须做完的项。

17. **第一人称/第三人称 HUD 与交互缺陷批（2026-12-07 11:39 所有者实测截图+参考图指出，只读核实，待排期，本条不自动触发代码改动）**：
> 所有者贴 4 张截图（1-3 为本软件当前实际画面，4 为所有者要求对齐的参考效果）提出 8 条问题。逐条只读核实（读源码，非转述，未执行任何命令）：
> 1. **死亡后环境被剔除（截图1：角色悬空、背景几乎只有天空）**：根因**未能完全确认，标 UNVERIFIED，需本机 trace 复核**。已排除的方向：`--death-visibility`/`--hide-ragdolls` 两个开关默认都是 `false`（`main_cli.h:175-178`），不会主动触发这个现象；`SpectateDirector`（`spectate_target.cpp:182` 注释）设计上是"相机留在原地，不切到尸体"，没有发现主动跳转到坏位置的代码。**可疑点**：世界可见性裁剪用的相机眼位来自 `renderer.observerFocusMapWorld()`（`main.cpp:13761-13777`），如果跟随的玩家死亡后其 `m_vecOrigin` 不再被服务器写入（变成陈旧值或某个边界默认值），而相机仍然读取这个实体的位置做 PVS 裁剪基准，就会把可见性锚定在一个几乎看不到几何体的 leaf——这与截图1"大片天空+零散几何碎片"的外观吻合，但我无法在本机验证这是不是真因。**建议诊断步骤**：所有者/F 在复现的那个 tick 上对比 `worldVisCameraEye` 的 trace 输出与被跟随玩家当时的 `m_vecOrigin` 读数，确认两者是否一致、是否落在地图实际范围内。
> 　**【更正 2026-12-08】** 上面"眼位读到陈旧 origin"的猜测只对了一半，以 §27.2 第8条、§27.3「§17.1 死亡剔除」行为准：真正原因是死亡后换镜头的飞行段，眼点扫过 PVS 极小的合法 leaf，PVS 裁剪把建筑全裁掉（只切 `--world-vis-clip` 的 A/B，天空占比 81.4%→15.8%）。修复已合入 `b4442e6a`（带簇三角形保留比例下限 5%），固定机位复测见 §27.5。
> 2. **准心消失（截图2、3：第一人称画面看不到准心）**：**已确认准心的触发条件链**（`main.cpp:23106-23109`）：`!sniperZoomed && g_cliFirstPerson && !g_debugCamera && !chaseCameraActive() && g_cameraMode.mode()==FirstPerson && !hudOffCli && !shellFsHudHidden && !g_workspaceDeathCamera.valid`——八个条件全真才画准心，任一为假就不画。截图里角色明显活着、持枪瞄准，理论上应该满足条件。**无法在本机复现确定具体是哪个条件翻车**，怀疑点排序：①`g_workspaceDeathCamera.valid` 如果在该玩家此前死过一次后没有正确复位（代码里有多处显式 `=false` 的复位点，`main.cpp:18007/22840/22888`，需要逐一核对是否覆盖了"切换到当前这个活人"的路径）；②`sniperZoomed` 的判定读的是 `demoNetworkSummary.playerVisibility` 里该玩家在当前 tick 之前最近一条采样的 `zoomed` 字段（`main.cpp:23096-23101`），如果采样稀疏导致读到了很久以前"开镜"的陈旧状态，会误判成"正在用狙击镜"从而抑制准心（这条即使目标拿的根本不是狙击步枪）。**建议诊断**：对复现截图的那个 tick 跑一次带 trace 的回放，读 `hudSetCrosshairActive` 那一行实际传入的八个布尔值。
> 3. **当前观察玩家血量应显示在准心正下方（第一/第三人称、工作区/全屏都要）**：**数据已经打通，但显示位置不对**。`observedHealth`/`observedHealthKnown` 已经在 `main_hud.cpp:2663-2664` 被填充，并传到 `ui_shell.cpp:1451-1476` 绘制——但那里画的是**左下角一张卡片**（名字+兵种+HP+Uber%），不是"准心正下方"。需求是新增一个单独的、锚定在屏幕中心（准心同一水平位置、往下偏移固定像素）的小血量读数，和已有的左下角卡片是两个不同位置的东西，不能复用同一段代码改坐标（左下角卡片可能还有别的用途，需要保留）。
> 3b. **【数据源已修 2026-12-07】** 上面这条之外还有一层更上游的错：**读数一直在读错实体**。`hudState` 原来取 `demoNetworkSummary.lastViewEntity`，而旁观者录制的 demo 里这个值恒为录制者自己——同一段 snakewater 18000 tick 抓帧共 141 帧 trace，`viewEntity=1` 占满 141 行，而它 health=1、没有活动武器 ⇒ 准心下方那段读数恒为 `HP 1  AMMO ? / ?`；左边的名字行走的是 relay（`main_hud.cpp:2336-2338` `relayUsable ? relayEntity : summary.lastViewEntity`，relay 实体就是 spectator 目标），同一段里 HP 出现 17 个不同取值。修法是先算一个 `hudTargetEntity` 供两者共用：`observedPlayer`（第一人称取 POV eye，否则取 relay 的 director target）优先，解不出才回退——工作区保持原有顺序，播放态回退 director target 再 `lastViewEntity`；同时新增 trace 行 `hud: target entity=… spectateTarget=… focusValid=… health=… clip=…` 供门禁断言。证据在 `evidence/§17.3-hud-target/`：修后同一抓帧 141 行全部 `entity==spectateTarget`（随旁观交接变 2/3/4/6），health 取值集合与名字行 HP 完全一致（1/14/42/52/80/97/107/125/137/141/150/159/165/185/200/236/245/260）；POV demo 回归 `health=200 ×21 / 110 ×3 / ? ×1` 与修前逐值相同。**未覆盖**：准心下方那段独立读数（`text4`）的代码还在 §17.3 的 HUD 分支上未合入，本条只修它读的那份状态；POV 模式下名字行仍按 director target 取名（镜头所在实体是 9，名字行点名 13/15）属既有行为，留 follow-up。
> 4. **双窗口模式下，鼠标在第二个窗口（pane 1）时交互逻辑应和第一个窗口一致**：**只读核实发现是真实的半成品，不是所有者感觉错了**——右键拖动旋转（`main.cpp:4271-4275` `orbitPaneCamera(1u,...)`）和滚轮缩放（`main.cpp:4283-4284` `zoomPaneCamera(1u,...)`）**确实已经按 pane 分流**；但键盘 WASD 自由视角移动（`main.cpp:23235-23253` 的 `g_workspaceFreeCamera`）**完全没有按 `g_activePane` 分流**——这段代码只认一份全局的 `g_workspaceFreeCamera`，不管哪个 pane 是 active，WASD 永远只移动这一份相机，等于 pane 1 处于自由视角时按 WASD 没反应（或者动的是 pane 0 的相机）。另外 `requestPlayerSwitch`（`main.cpp:2870-2895`）虽然正确读取了 pane 1 的相机模式来判断"是否该拒绝"（`main.cpp:2874`），但实际推入队列的 `followQueuePush(...)` 调用**没有带 pane 参数**（`main.cpp:2883`），需要核实这是否意味着切人（鼠标左右键切下一个/上一个玩家）在 pane 1 激活时实际驱动的是共享队列/pane 0 的 director，而不是 pane 1 自己的 `g_pane1Director`。**这两处（WASD 自由移动、切人队列）需要补齐 pane 1 分支，仿照已有的 orbit/zoom 分流写法**。
> 4b. **【已修复 2026-12-07（w6-pane1，分支 task/pane1-camera）】** 上面点名的两处缺口都补齐了：单窗自由相机的常量与算式逐字抽到 `native/include/free_camera_step.h`，主树新增 `g_pane1FreeCamera` + `g_freeCameraDragPane`；`beginFreeCameraDrag(pane)` 同时服务工作区点击预选和单窗左键拖动（顺带修掉 pane 0 的 FreeLook 吞掉 pane 1 点击）；pane 1 首次输入才用 `cameraPoseMapWorld` 播种（渲染器没有 pane1 orbit getter），离开 FreeLook 清 pose；pane 0 的按键分流改成 `pane0Steers = !g_paneSplit || g_activePane==0u`；`FollowQueuedCommand` 加 `pane = -1`（-1=旧语义），`requestPlayerSwitch`/面板选取/`--pane-follow` drain 都显式带 pane。纯算式探针 `native/tools/camera_probe.cpp` 11 条 + 门禁 `tools/pane1-camera-check.sh`（逐名 `grep -Fqx "PASS <name>"`）实测 `PANE1-CAMERA=PASS checks=12`；产品侧接线在 `docs/proposals/pane1-camera-main-cpp.patch`（21 hunk +140/−29），已在 merge-all 落地并 `BUILD_RC=0`。**未覆盖**：仓内没有用 `--pane-split` 的自动化门禁，分屏事件层仍只能人工冒烟（看 trace `pane1: … src=free`）；队列 pane 化略超"纯 WASD"范围，可整体剔除（当前向后兼容）。
> 5. **子弹轨迹和投射物抛物线不够明显**：`bullet_tracer.cpp:12-28` 现有常量：`kLingerSeconds=0.6`、`kAlphaStart=0.9`/`kAlphaEnd=0.3`、颜色按队伍区分（红 `[1.0,0.45,0.35]`/蓝 `[0.45,0.75,1.0]`/无队伍 `[1.0,1.0,0.85]`）——**没找到线宽常量**，说明子弹轨迹线宽可能用了渲染管线的默认值（未在本文件单独定义），这正是"不够明显"的直接原因之一：有颜色和透明度曲线，但粗细没有专门调过。投射物（火箭/粘弹）抛物线轨迹线同理，本会话未继续往下查其具体线宽/颜色来源（时间关系，标 `UNVERIFIED` 待排期时细查）。**建议**：先给子弹轨迹和投射物轨迹各自新增一个线宽常量（当前没有就是最大嫌疑），再视觉对比调色。
> 5b. **【已修复 2026-12-07，commit `1850e878`，合入 `e206575b`】** 根因确如本条推测：段结构里根本没有宽度字段，overlay 每段 2 顶点 + `LINELIST`，所以线宽恒为 1 物理像素。修法是世界空间 6 顶点 ribbon + `TRIANGLELIST`：`BulletTracerSegment::halfWidth`（`native/include/native_renderer.h:429`）、段保留在 `native/src/native_renderer_overlay.cpp:2844`、每帧用本 pane 的 `frameEye_` 现场建 quad（`native/src/native_renderer_overlay.cpp:897-931` 校验/存段、`:933-1053` 建 quad、`:1040` 提交 `TRIANGLELIST`）、宽度常量与赋值在 `native/src/bullet_tracer.cpp:20-34`/`:163`。**弃用**的另一条路由（在 `overlayVertexSource` 的像素厚度通道 `native/src/native_renderer_shaders.cpp:1204-1205` 里补 `NORMAL0`）被否：要改 shader 且拿不到额外证据。证据（`bullet-tracer-check.sh`，`A15-BULLET-TRACER=PASS`，exit 0）：A 段 13 PASS，含新断言 `segments_carry_uniform_positive_half_width`；B 段 4/4 变异全红（range/alpha/pitch/team colour 四类）且源码按字节还原；C 段产品实测 `--bullet-tracer bogus` rc=13、默认帧 == `on` 帧（`a8fddeb5…`）、trace `segments on=1 off=0`、on≠off（`948f2f9b…`）；线宽断言读到的墨迹 **ink=2731 px、thickness=8.642 px**（改前 1 物理像素 `LINELIST` 为 326 px / 1.000 px），红控把 `halfWidth` 置 0 后 ink=0 px / thickness=0.000 px 断言转红、还原后回到钉住的绿帧。证据目录 `evidence/§17.5-tracer-width/`（README/before/after/red-control/gate.log）。**仍未定**：`kTracerHalfWidth = 0.5f` 是**世界单位**半宽，没有零售录像出处（`[S]` 缺失），因此标 **UNVERIFIED**、留 `TODO(§17.5-followup)`，随距离自然变细这件事本身也还没对着零售画面标定；**blast radius**：`settings_.bulletTracer` 默认开，其它在开火后 40 tick 窗口内抓帧的门禁可能因线变粗而变红，需按静态扫描结果定向复跑后再决定是否重钉，不得顺手放松断言。
> 6. **医生视角要显示 Uber**：**数据链已确认打通**——`broadcast_hud.cpp` 的side-panel 医生行本身就有完整 Uber 读数链路（`chargeKind`/`chargeActive`/`uberSeconds`，`broadcast_hud.h:44-51/108-109`），`main_hud.cpp:2666-2672` 也确认了"当观察目标自己是医生且 `gun.hasChargeLevel` 时，填充 `observedChargeKnown`/`observedChargePercent`"这条路径存在且条件合理（按 `owner==observedEnt` 匹配，不是瞎猜）。**结论**：底层数据没问题，如果所有者实际看不到，大概率是第3条"位置不对"或下面第7条"默认不开"的连带问题，不是这条本身缺数据。
> 7. **全屏模式 UI 要对齐参考图4（左右两队血量+兵种+Uber，上方比分+队名，伤害数字更大+白字黑描边）**：
>    - **左右两队面板+顶部比分**：`broadcast_hud.cpp` 结构上确实是"两侧队伍栏+顶部队名比分"布局（`teamName()`、`redTeamName`/`bluTeamName` 字段、`labelSize` 绘制调用见 `broadcast_hud.cpp:102/234/244`），和参考图4的整体结构一致。**但 `--hud-broadcast` 默认关闭**（`main_cli.h:650-656` 注释原文："Off in every run that does not pass it, which is every run the existing pixel gates make, so a launch without the switch stays byte-identical"）——这是刻意的默认关闭设计（避免破坏像素门禁基线），不是 bug，但意味着所有者如果没有特意打开这个开关（或触发 `g_d2dBroadcastEnabled` 对应的 UI 入口），就只会看到基础 HUD，不是这套两栏布局，这能解释"看到的全屏 UI 不像参考图"的部分原因。
>    - **地图模式自动识别（KOTH/5CP/推车三种 UI 不同）**：**全仓库核实为零实现**——搜索 `CTFObjectiveResource`/`CTeamTrainWatcher`（控制点归属/推车位置的数据源）只在 `minimap.h` 里出现过（小地图用的固定地图边界表），渲染/HUD 侧完全没有解码这两个类、也没有任何按 `koth_`/`cp_`/`pl_` 文件名前缀判断玩法类型的代码。这正是 11-23 设计文档里规划的 **H2（目标进度条）从未开工**，本条核实后确认其状态依然是"未开工"，不是"做了但有 bug"。
>    - **伤害数字更大+白字黑描边**：字号现在固定写死 `13.0f` 像素（`native_renderer_frame.cpp:2840`），颜色默认已经是白色 `{1.0,1.0,1.0,1.0}`（`native_renderer.h:1981` `SceneText::colour` 默认值）——**颜色部分其实已经符合要求**，字号偏小是真的。但黑色描边**完全没有对应的数据结构**：`HudPrimitive`（`native_renderer.h:1949-1969`）和 `SceneText`（`native_renderer.h:1977-1985`）两个结构都没有 outline/stroke 字段，描边效果目前技术上画不出来，需要新增（常见做法：同一段文字先在周围 4-8 个像素偏移位置画一遍黑色再在原位置画一遍白色，或者直接扩展 DirectWrite 文本绘制加描边样式）。
> 8. **自动识别 KOTH/5CP/推车三种模式并切换对应 UI**：与第7条第二点是同一件事，合并在此一并排期，不重复开工。
>
> **本条目优先级与依赖关系建议**：
> - 第2条（准心）、第3条（血量跟准心对齐位置）、第4条（双窗口pane 1 WASD/切人分流）三项定位相对明确、改动范围小，建议先做。
> - 第7/8条（全屏UI对齐参考图+地图模式识别+伤害数字字号/描边）是本批工作量最大的一项，涉及新的解码（CTFObjectiveResource/CTeamTrainWatcher）、新的渲染能力（文字描边）、新的分支判断（地图前缀→UI布局），建议单独开 worktree，不要和第2-4条混在一个分支里改。
> - 第1条（死亡后环境被剔除）和第5条（子弹轨迹/抛物线不够明显）都标了 `UNVERIFIED`，需要所有者/F 本机先跑 trace 或细查渲染参数确认根因，再决定修复方案，本会话给出的只是诊断方向不是确诊结论。
> - 第6条（医生Uber）本身数据链没问题，预期会随第3条位置修复后一并解决，不需要单独开工。

18. **二批实测截图问题（2026-12-07 11:53 所有者贴8张截图指出，只读核实，按置信度分级，待排期）**：
> 所有者贴8张截图（按附件顺序编号1-8）指出一批新问题。逐条核实源码（非转述，未执行任何命令，部分结论因无执行权限只能给出诊断方向）：
> 1. **【高置信度，建议最高优先级】图8 POV几乎不能看（人物不动、突然闪现，只看到伤害数字跳和人物开枪）：根因已确认——单点实体插值默认关闭**。`main_cli.h:168` `g_cliEntityInterp = false`（CA-02c 功能，`--entity-interp on` 才开）。本任务清单第1/2份摘要早就记录过这条开关"默认关"的事实，但此前一直当作"产品级功能已接入待验证"的中性状态记录，**从未被识别为导致 POV 播放体验崩溃的直接原因**。插值关闭时实体位置直接跳到下一次网络更新值（无补点），STV 录像因为是服务器侧全量录制、每个实体更新频率高，关闭插值时跳变不明显；而 POV 录像是客户端视角录制，玩家entity的更新频率天然更稀疏（不在客户端兴趣范围/视野内的实体更新间隔更长），关闭插值的后果被放大成"定住不动，下一个包来了突然跳到新位置"——伤害数字和开火特效是事件驱动（不依赖实体位置插值），所以这两个仍然正常跳动/触发，和截图描述完全吻合。**建议**：把 `--entity-interp` 默认翻转为 `on`，走与 A11/A12/cosmetics/gameplay-fx 等既有默认翻转项相同的三件套流程（OFF 态两族 pin SAME、ON 态真实触发 PASS、变异测试红），这应该是本批里性价比最高的一项——开关已经存在、功能已经写好，只是没人把默认值切过来。
> 　**【更正 2026-12-08】本条结论错误，保留原文只为记录判断过程。** 双击启动的交互播放从 `f37ff5c6` 起就默认开插值（`main.cpp:8293-8300` 的 `defaultPlayerInterp`），`main_cli.h` 里的 `false` 只影响门禁/截帧这类无窗口运行。真因是被回收复用的实体槽位带着多个生命周期，插值器一律拒绝，见 §27.2 第1条；已修复合入（`ba53ff83`+`f64f5f3e`，`CA02B-ENTITY-INTERP=PASS`）。
> 2. **【中高置信度】声音系统不管多远都很大：机制已确认，触发条件未定位**。`audio_player.cpp:498-501` `AudioEventScheduler::mixFor()`：`if (!listenerValid_) return {1.0f, 0.0f};`——听者位置无效时直接返回满音量、零衰减，这是刻意设计（`main.cpp:16660-16661` 注释："非有限 listener = 不衰减，而不是吞掉事件"，即宁可全音量也不要静音一个本该播放的声音）。听者位置来自 `g_scenePovEye`（第一人称时）或 `renderer.cameraPoseMapWorld()`（其余情况，含第三人称/自由视角）。**没能确认 `cameraPoseMapWorld()` 在什么场景下会返回失败**——如果某些常见场景（如截图1/3的第三人称/双窗格模式）下这个调用经常失败，就会导致所有声音全程满音量，和"不管多远都很大"完全对应。**建议诊断**：在复现的录像/tick 上加 `--entity-interp-trace` 之外另需要一个监听器状态的 trace（当前代码在 `main.cpp:16693` 附近已有 `g_playback.tick % 64 == 0` 的采样点，可以直接读那条 trace 里 `listenerSource`/`listenerValid` 的值，不需要新写代码）。
> 　**【更正 2026-12-08】** "听者位置长期无效"的假设不成立（§27.2 第5条）。真因是衰减曲线在 2048 单位处硬静音、且每个音效自己的音量级别（SNDLVL）解码后被丢掉。修复已合入 `802ad685`（`AUDIO-FALLOFF-CHECK=PASS`）。
> 2b. **【2026-12-07 13:24 F 实测 trace，推翻上面第2条的"听者长期无效"假设，证据 `docs/reports/DIAG-AUDIO-18.2-2026-12-07.md`】**：POV 录像（cp_sultry_b8a，`autorecord_2026-06-16_21-42-44.dem`，speed 4，capture tick 1200，`audio_mode=device`）实测 `audio: listener tick=128 valid=0 src=none`，但 **tick 256 起 `valid=1 src=pov`** 且位置随相机移动；`audio: advance tick=1200 ... seen=110 played=60 skippedVoice=30 missing=17 inaudible=17`——衰减确实在发生，不是"完全没衰减"。剩下的真实缺口：`mixFor()` 走的是**默认** `maxDistance=2048 / rolloff=1.0` 线性曲线（`audio_timeline.h:106-107`），逐事件/音效脚本衰减从未被读取（`VoiceSource` `audio_player.h:269-277` 与 `SoundPlaybackEvent` 均无衰减字段），曲线数值 TF2 soundmixer 未开源 ⇒ UNVERIFIED；`spatialReference_`（`audio_player.h:260-264`，36u inverse 参考模型）默认关。第三人称/自由视角下 `cameraPoseMapPath` 回退分支（`main.cpp:16676-16686`）**NOT MEASURED**。
> 3. **【低置信度，设计分析非实测】图2牌子旋转、图3场景错乱**：未能定位确切根因，只排除了一种可能并列出两条结构线索供后续排查：场景里的门/电梯/旋转招牌等"动态 brush"走 `demo_header_net.cpp` 的 `m_angRotation` 解码（与 DB-1 火车旋转 bug 同一条管线，该 bug 已修并验证 `439/0 PASS`，理论上这条通用修复也覆盖了招牌，除非招牌走的是另一条路径）；而编译进 BSP 的静态道具（`prop_static`）角度来自 BSP 自带的 StaticProp lump，完全是另一套独立解码，不受 DB-1 修复影响。图3的围栏/网状贴图呈现破碎多边形（而非正确的透明线网纹理），结构上更像 alpha-test/半透明材质没有被正确应用（代码里 `$alphatest`/`$translucent` 的支持面相当完整，`vmt_material.cpp:315-316` 能正确解析这两个 VMT 关键字，但这不代表运行时一定走对了分支）。**这两条都需要本机实测确认是哪个实体/材质、走的哪条解码路径，本会话无法仅凭截图判定。**
> 4. **【中置信度，排除了一种解释，未能确诊】图5/6地图黑块**：找到一处高度吻合的结构性线索——`native_renderer_world.cpp:473-477` 的代码注释明确写着"detail 图层的填充色是纯黑色，故意设计成这样，正常流程里没有任何顶点会采样到它；如果出现回归导致顶点意外采样了这个填充区域，画面上就会表现为'一块被压扁/涂黑的表面'而不是看起来还算合理的颜色"——这与截图里突兀的纯黑色块在描述上高度一致。但进一步核实发现：这个 bug 类别最知名的触发方式（`native_renderer_shaders.cpp:570` 注释描述的"插值后的 feature mask 从 16 被浮点误差变成 15.9999998，直接截断丢位导致误读到 detail 位"）**在我核对的三处世界材质着色器入口都已经用 `+0.5` 四舍五入修过了**（`native_renderer_shaders.cpp:464/571/604`），没有发现未修的分支。黑块有可能是同一机制在我没有查到的另一条路径（比如道具/模型材质的着色器入口，而不是世界材质着色器）复现，也可能是完全不同的成因。**建议诊断方向**：让 F 对着复现的 tick 抓一下该黑块对应三角形的材质名和 `featureMask` 实际值，直接验证是不是撞上了 detail 层填充色。
> 5. **【已确认，非 bug，文档/沟通缺口】"研究一下 tf2 的光照和材质系统，查看我的 TF2 cfg"——这个方向本身无法推进**：全仓库核实，渲染器代码里**没有任何地方读取 TF2 的 `config.cfg`/`autoexec.cfg`，也没有任何 `mat_*`/`r_*` 控制台变量的读取逻辑**。本播放器是完全独立的重实现——只从磁盘读取 TF2 的 BSP/VPK/MDL/VTF 等静态资源文件，从不启动 TF2 引擎本身，因此也完全不会执行、也不受用户 TF2 目录里的 `mastercomfig`/`autoexec.cfg`/`config.cfg`（包括 `cfg/overrides/` 下那几份）任何影响。本器的光照是独立实现的"Clean-Matte"竞技干净档（`LT-1..4`+`CA-03`，见本清单第4.2节），参数硬编码在原生代码里，跟用户游戏内的画质/光照设置完全无关。**结论：调整 TF2 的 cfg 不会改变本播放器里任何一点画面效果，黑块和"乱码"问题只能从本项目自己的渲染代码里查，不要去对比或修改 TF2 本身的设置。**
> 6. **【已确认，设计方向性缺口，非 bug】启动器分析完成后应有按钮弹出新窗口看对局数据（logs.tf 式布局）——功能已存在但形态不对**：核实发现这个功能**不是从未开工**（此前 11-23 设计文档的 "I6 统计引擎+面板" 一直被认为"未开工"，这个认知现在要更新）——工作区顶部已经有一个"数据 · F8"按钮（`ui_d2d.cpp:1983`），点击会切换 `impl_->matchStatsOpen`（`ui_d2d.cpp:2300-2305`），数据来自离线计算的 `DemoMatchStats`（`demo_match_timeline.h/.cpp`，`g_launcherImport.matchStats`，`main.cpp:5336-5338`，不依赖网络）。**但这个面板是在同一个窗口内切换显示/隐藏的 D2D 覆盖层（overlay），不是所有者要的"弹出一个新窗口"**。另外要注意区分：仓库里还有一个完全不同的 `logstf_panel.cpp`/`logstf_viewer.h`，那是基于 WebView2 浏览器控件嵌入主窗口内的"logs.tf 网页面板"，**需要联网、需要用户手动粘贴一个真实的 logs.tf 网址才能用**，跟所有者想要的"离线自动计算的对局数据面板"是两个不同功能，不要混淆或指望那个控件解决这次的需求。**如果所有者确认要的是独立弹出窗口（而不是当前这种同窗口内覆盖层切换），需要新开一个真正的子窗口（`CreateWindowExW` 新顶层窗口而非 `WS_CHILD`），把现有 `DemoMatchStats` 数据接到新窗口的绘制逻辑里，这是一个新的小工作量 UI 任务，不是从零做数据层。**
> 7. **【未定位，仅给出排查方向】图6天空盒缺一块**：全仓库搜索未找到明确的 3D 天空盒专项已知 bug 记录，也没找到天空盒渲染层与地图主渲染之间明显的深度/排序冲突代码线索。截图里缺失处表现为一块颜色/亮度明显不同的梯形区域，和周围天空颜色不连续——**结构上像是 2D 天空盒背景与 3D 天空盒摆放的几何体之间衔接处的深度测试或 fog 过渡没有完全覆盖**，但本会话未能在代码里锁定具体文件行号，需要 F 本机复现这个 tick 开 `--world-depth` 或类似已有的调试视图核实那块区域到底有没有几何体、以及它读到的材质是什么。
> 8. **【未定位到位置不实时的具体机制，但排除了一种猜测】图7全屏模式下血量和子弹数量不是实时跟踪的**：`main_hud.cpp:2678-2698` 构建这段"HP xxx AMMO xxx"文字（锚定在准心下方，和之前任务第17项第3条要求的位置一致，说明那条已经落地）时，确认这段文字本身**已经被纳入去重发布的 `key` 签名**（`key += vitals.text` 在 `main_hud.cpp:2698`），也就是说"血量/弹药文字变了却没有重新发布"这个最常见的那类 staleness bug（本项目里反复出现过的"签名没把某个字段带进去"模式）在这里并不成立——**不是这种已知模式的 bug，说明问题出在更上游**：很可能是喂给这段文字的 `target.health`/`target.clip`/`target.reserveAmmo` 本身在某个环节没有按帧刷新（比如这些值的来源快照只在特定事件触发时更新，而不是每帧/每 tick 读最新值）。本会话未能追到这些字段的具体赋值源头做进一步确认，需要 F 在 `main_hud.cpp` 里往上游找 `HudPanelTarget`/`target` 的构建处，确认它是不是每帧都重新从当前 tick 的实体快照读数，而不是缓存了一份旧值。
> 8b. **【上游猜测已证实并修复 2026-12-07】** 往上游找构建处这个方向是对的，而且比推测更具体：不是快照没刷新，是 **`hudState` 读错了实体**——播放态读的是 `demoNetworkSummary.lastViewEntity`，旁观者录制的 demo 里那就是录制者本人（health=1、无武器），所以看起来"不实时"。修法与证据见上文 `> 3b.`。
> 9. **【无法判定，需要所有者澄清】"这里为什么会有控制点"**：所有者这句话排在8张图最前面但没标"图几"，推断可能指向第1张截图（cp_snakewater_final1 双窗格画面）。只读核实：`cp_snakewater_final1` 本身就是一张真实的 5CP（五控制点）地图，这张图出现控制点相关的 HUD/标记，结构上是**预期内的正常现象**，不是 bug——除非所有者想说的是"这张demo本不该是这张地图"或者指的是截图里某个我没能识别出来的具体视觉元素（比如某个图标、某条UI文字）。**本会话无法仅凭截图内容判断所有者具体想问的是什么，需要所有者明确指出是哪一张图、图中哪个位置。**
>
> **本条目优先级建议**：
> - 第1条（POV实体插值默认关）置信度和性价比都最高，建议第一个做——开关已存在，只需走三件套翻默认流程。**（2026-12-08 更正：此判断错误，见上方第1条更正，已按真实根因修复合入。）**
> - 第2条（听者无效时满音量）已经找到确切的代码触发机制，只差确认"什么场景下监听器会失效"这一步，建议第二优先：F 本机抓一次 trace 就能确认，成本很低。
> - 第5条（TF2 cfg 无关）和第6条（对局数据面板已存在、只是窗口形态不对）不是代码bug，是认知更新和设计澄清，建议直接按本条记录的结论处理，不需要额外排查。
> - 第3/4/7/8条（招牌旋转、场景错乱、黑块、血量不实时）目前都只有结构性线索，没有确诊，需要 F 本机针对具体 tick/实体抓 trace 或材质名才能往下走，建议打包成一个"本机诊断清单"交给 F，而不是直接派工去改代码。
> - 第9条需要所有者先澄清指的是哪张图、哪个元素。

### Phase 4（M2 → M7 发布收口）
| 里程碑 | 触发条件 | 目标时间 |
|---|---|---|
| **M2 统一翻默认** | Phase 1–3 全绿（含 `LT-1..4` + `CA-03` Clean-Matte 完整验收） | 12 月上旬 |
| **M3 重生成基线 + 目视** | M2 完成 + D-34 强制 apply + 所有者目视全「是」 | 12 月中旬 |
| **M4 N28 冻结 & M5 N29 走查** | **第二台 Windows 机器（所有者 12-05 前就位）** 十步走查 + 跨厂商复核 `deviceFlags=0x8` | 12 月中下旬 |
| **M6 N30 & M7 v0.1.0 私有 Release** | `VERIFY-RELEASE=PASS 14/14` + N29 通过 | **2026-12-23～12-28** |

## 6. v0.2 范围与永久不做清单

- **移出 v0.1（v0.2 排期）**：`T96/L8 v8c`（四臂未过已移出）、高配光照（`dlight`、实时阴影、高配 Phong/Rim/Bump/HDR/Bloom）。
- **2026-12-02 所有者裁决拉回 v0.1 活跃范围**（原在此列，见 `V02-BUFFER-RECLAIM-2026-12-02.md`）：`DB-1`（父级旋转 parity，影响 Payload 弯道挂载物）、`DB-4`（动态 brush per-tick pose，影响会动的门/电梯/吊桥）、`A8/A11/A12`（动画移植，含蹲姿旁路+修 B-1 aimYaw恒 0 bug）均批准排期。`D-28` 已按同日裁决完成文档收口（见 §3 与 `D-28-CLOSEOUT-2026-12-02.md`），不再占活跃实现范围。`D-29` **2026-12-02 11:47 所有者裁决：批准实现**（见 `D-29-IMPLEMENTATION-APPROVED-2026-12-02.md`）。确认结论：class-keyed instancebaseline（`demo_header_strtab.cpp:460-493`，已实现，按class静态基线）与 `svc_PacketEntities` 的 per-entity 双槽翻转位（`demo_header_entity.cpp:255,258`，**读到但从未使用**——确认是两套独立机制，与那13类差异无关。真实缺口已坐实：当前 `deltaBaseUnavailable`（`:264-276`）完全依赖`entityHistoryPackets`历史查找，没有利用协议设计的双槽机制，`entityHistoryHasGap`时会比协议本身能做到的更容易判定解码不可用。排入 Phase 3 就绪队列。 **A11+B-1 已合入（`1bcd06f8`）：** 纯脚部/aim 状态机 + 蹲姿/受击族优先级；`--foot-orientation` 默认关，OFF `aimYaw=0`（B-1 原状）、ON `-32.419`/`+74.648`；新 pin alpha `68fc0c59…`/beta `b4da48ee…` SAME，OFF 双跑 `66612fac…`、ON `acdb3ad4…`，ZERO_AIM 负控与 clamp/rate/family 三变异全红；`A11-FOOT-ORIENTATION=PASS`。**2026-12-02 19:34 所有者汇报：A8（8向移动混合）已合入（`9f959ede`）——CLOSED；A12（手势层完整实现，区别于本节前文已完成的默认翻转）已合入（`59a5e936`）——CLOSED。**
- **`D-26` 2026-12-02 11:44 所有者裁决：批准语义变更，范围=全部（玩家+实体动画一起做，不是设计稿推荐的仅玩家保守范围）**（见 `D-26-SEMANTICS-APPROVED-SCOPE-ALL-2026-12-02.md`）。`timeline-check.sh` D-26 行判定从 CANNOT-RED 改为 CAN-RED；所有 skinned 实体（不仅玩家）都要套用 `phaseForTick()` 纯函数相位计算，原设计稿工作量估计（1.5-2天实现+1天门禁证据）仅覆盖玩家范围，扩大后实现方应重新估算，不能套用原估。排入 Phase 3 就绪队列。
- **永久不做**：`LOD1+`、受击动作（`R4`/FLINCH）、布娃娃。

## 7. 所有者待办（需你拍板）
1. **第二台 Windows 电脑（12-05 前）**：用于 M5 N29 干净走查及 AMD/Intel 跨厂商复核 `deviceFlags=0x8`。
2. **M2 翻默认档位确认**：`LT-1..4` + `CA-03` 返工全绿后，确认 M2 是否直接将 `clean-matte` 设为默认视觉档。
3. **3A 公开库解封**：完成 3A 阶段 1–2 前，保持 `tf2-demo-player-native` 推送 `DISABLED`。

---

> **2026-12-03 11:57 所有者汇报（UI 外壳 S2–S6 与 P4 默认翻转全部合入 `task/merge-all`）**：
> - **UI 外壳 S2–S6**：
>   - `task/ui-s2`（`276d2159` → merge `7991f1a0`）：`planShellLayout`、7 组 Win32 中文菜单/工具栏/状态栏、`ui_strings.cpp`、快捷键实时追踪、`--ui-shell on|off|bogus`。
>   - `task/ui-s3`（`bd9f2617` → merge `6358eccc`）：右侧可折叠 `WC_LISTVIEWW` 玩家面板（RED→BLU 排序、单击/双击触发 `requestFollowPlayerEntity`、`Tab`/菜单折叠）。
>   - `task/ui-s4`（`4b691a2e` → merge `fccc304c`）：扫描期预计算时间轴标记（Uber 边、击杀、书签），`NM_CUSTOMDRAW` 绘制并随书签增删刷新（`uber=18 kills=109`）。
>   - `task/ui-s5`（`9de32e3d` → merge `9e383448`）：全屏 D3D 叠层（独立开关 `g_uiShellOverlayVisible`、`Shift+H`/菜单/`--hud-off` 一键全隐与 `--ui-shell off` 全屏像素字节一致、右上角 6s TTL 最多 5 行击杀播报、左下角观察玩家 HP/Uber、右下角提示、底部 2 秒闲置淡出播放条及点击/拖拽分发、全屏自动广播 HUD）。
>   - `task/ui-s6`（`5babd084` → merge `d15afbe3`）：翻转 `g_cliUiShell` 默认 `false` → `true`（`native/src/main_internal.h`），`--ui-shell off` 保留旧布局基线（`a3051ef4...`），默认与 `--ui-shell on` 字节一致（`691d60d2...`）。
> - **P4 游戏内玩法特效默认开启**：
>   - `task/p4-gameplay-fx`（`7e19b2f2` → merge `44f4d1aa`）：翻转 `native/src/main_cli.h:158` `g_cliGameplayFx` `false` → `true`（维持 `kGameplayFxPartAll`、`uber-source=medigun`）；修正 `p4-fx-aura-check.sh` 显式传入 `--gameplay-fx off`；新建并登记 `gameplay-fx-check.sh`（于 `docs/GATES-UNREGISTERED.md`）。
> - **`task/merge-all` (`44f4d1aa`) 集成验证结果**：
>   - `GATE-LINT=PASS`（3 files, 0 findings）；`GATE-REGISTRY=PASS gates=115 registered=54 excluded=61`；
>   - `build-target.sh tf2_core tf2_demo_native native_ui_probe` `rc=0`；`native_ui_probe.exe --self-test` PASS；
>   - `ui-shell-check.sh --unlocked` → `UI-SHELL=PASS`（25/25 探针项 + S2–S6 实机项 + 6/6 变异全红）；
>   - `gameplay-fx-check.sh --unlocked` → `GAMEPLAY-FX=PASS`（6/6 探针项 + 默认与 `--gameplay-fx on` `5709d056...` 一致、与 `--gameplay-fx off` 差异 `69675` 字节、`beams=1 auras=1 sprites=11 ribbons=40` + `m_bHealing`/`m_iWeaponState`/`drawGameplayFxPass` 3/3 变异全红）；
>   - `p4-fx-aura-check.sh` → `P4-FX-AURA=PASS checks=16`（`69733` 字节差异）；
>   - `MSYS_NO_PATHCONV=1 bash tools/warn-check.sh` → `WARN-GATE=PASS new=0 fixed=0 same=0`（`tus=192`）；所有临时功能 worktree（`t102`–`t107`）已清理，锁已释放。
> - **按所有者安排仍留待后续**：D-21 整链复跑（`verify-all` / `verify-release`）、既有输入/仪器红（`quality-audit`、`quiet-capture --device`、`map-geometry-lighting`）、桌面便携包随 `44f4d1aa` 重打包、M2–M7 发布线。


> **2026-12-04 12:45 四职业像素链重钉完成（T62 class-pixels）**：
> - **两个缺陷都是「门禁在读自己」**，不是世界绘制回归：
>   1. `--world-entity-id`（view 9）把每个没有 id 的实例按自身调色板颜色提交，paint-family 网格即白色 `(1,1,1)`，id 分支原样返回 —— 实测 snakewater tick 64161 整帧 100% 白、身体掩膜 0 px。修复：在 push 点（地图网络模型、BSP 静态道具、饰品）把这一类挡掉并计数（`scene: idPass withheld mapModels=64` / `staticProps=428 cosmetics=1`），写 id 颜色的那一处再加 `!draw.mapStaticProp` 护栏。**计数而不是静默缩小绘制表**，否则这条读法不能当证据。
>   2. 台账 `label=` 写的是 PoseGrid 权重最大的 layer，或「无绑定/无采样」分支里的整句诊断，而 t61 把 `label=` 与 `anim: pick` 的 chosen clip 对齐。走路中的身体会报 `stand_PRIMARY`，soldier/medic 因此被一个「从来不是所选 clip」的字符串判红。修复：drive 块把真正提交的 clip 带到 `ledgerPickedLabel`，两个无 clip 分支写 `-`，整句留在 `animationStats.lastReason`。
> - **Scout 行换 tick**：旧 pin 抓在 `9fea1d10`（2026-11-10），**早于静态道具组装 `8fea2539`（2026-11-12）** —— 旧纹理帧是一个没有道具的世界，所以它「能动」。道具画出来后 e15 身后的眼睛（`-250,0,+58`）正好在一摞原木里：id 视图仍画出 3193 px 的身体，同一块像素在纹理帧里是原木断面，animated/off 逐字节相同、读 0.00%。绕转扫描显示身体只在 yaw≥90 才露出，那不是本文件的相机契约。改抓 tick 20371 的 **Scout e3**（4749.5,-1386.2,-146.3），相机几何一字未动，只换 tick —— 与 Soldier(63000)、Medic(64000) 两行既有做法一致；新帧里 Scout 3237 px、角落里 Soldier 300 px，主体差一个量级。
> - **`tools/propose-class-pixel-refresh.py` 取错身体**：它取 receipt 的**最后**一条 `BODY ` 行，`pin-provenance-check.sh` A19 取**第一条**；新 Scout 帧有两具身体，台账写了 Soldier，A19 把 4 类判红 2 类。t61 按掩膜从大到小打印，第一条即主体，工具改为取第一条。
> - **实测结果**（product `8fbb22f46b26a3083209df61292a5d4ef047856a9f1e6566a3dcfb58ef5662b3`）：`class-pixels-check.sh` 四职业 **4/4 PASS** —— demo 4438 px / 83.44%、scout 3237 px / 85.54%、soldier 4591 px / 87.87%、medic 6307 px / 65.67%，identity 两次抓取逐字节相同、四类 phase 全 `maxDeltaCycle=0.000000`；`propose-class-pixel-refresh.py --apply` 重写 4 份 `provenance.json`；`pin-provenance-check.sh` → **`PIN-PROVENANCE=PASS (84 assertions)`**。
> - 提交：`4292fb88`（源码 + targets + 16 帧 pin）、`17e6a555`（refresh 工具取首条 BODY + 台账重写）。
> - 另记一条诊断教训：`anim: ent=N` 行只表示该实体**被采样**，不代表它**被提交成 draw** —— 用「换一个 scout 身体（e3/e10）」绕开取景问题时发现它们根本不在 `entity: id=` 台账里；`animsum: tick=` 报的是采样时刻的 tick，与 `--capture-tick` 不是同一个数，挑候选不能拿它当基准。

> **2026-12-04 13:45 便携包随新 exe 重打（收尾）**：
> - **exe 与身份**：`native/build-nmake/tf2_demo_native.exe`（`8fbb22f46b26a3083209df61292a5d4ef047856a9f1e6566a3dcfb58ef5662b3`，4213760 B）连同重新生成的 `tf2_demo_native.identity`（`contentBinding=carried`、`sourceContent=87151fa0…`、`sourceTree=1df176e3b48c`、`dirtyTracked=0`、`dirtyUntracked=4082`、`buildUtc=2026-12-04T05:04:13Z`）一并复制进 `C:\Users\Administrator\Desktop\TF2-Demo-Player-Portable\`。
>   - 为什么是 `carried` 而不是 `recompiled`：`write-identity-sidecar.cmake:118-125` 的规则——exe 字节与侧车已描述的相同就保留它描述过的那份内容哈希。先跑 `cmake --build --target tf2_demo_native` 只刷新了 build stamp 的输入（`tree=1df176e3b48c`），侧车由 `tf2_identity` 目标单独写（`tf2-identity.cmake:37 add_custom_target(tf2_identity ALL)`），所以补跑 `--target tf2_identity` 才把 `sourceTree` 从 `fd4a8e49487f` 换成当次提交的 `1df176e3b48c`、`dirtyTracked` 从 46 清到 0。
> - **包内容**：`LICENSE` / `README.md` / `RELEASE-NOTES.md`（= `docs/reports/V0.1.0-RELEASE-NOTES-2026-12-03.md` 现在的全文，10493 B，已含 §1d）/ `THIRD-PARTY-NOTICES.md` / `VERSION.txt` / `run.bat` / exe / identity。冒烟产生的 `settings.ini`、`ui.ini`、`.scratch-pkg-smoke.log` 已删除，包是干净的。
> - **冒烟**（`D:/_scratch/pkg-smoke.sh`，包目录内直接跑，1280x720，tick 64161，speed 8）：`--version` → `package=tf2_demo_native version=0.1.0 versionCode=100` + `identity=sidecar` + `sourceContent=87151fa0…`，`rc=0`；采集 `rc=0`，出帧 2506566 B `smoke.bmp`，trace 12594612 B，`gpu: world debug view=textured`、`capture: armed requested=64161 frame_tick=64161`、`scene: setInstances draws=524 markers=32 playerDraws=1 propDraws=94`。
> - **zip**：`Compress-Archive -Force` 重打 → `C:\Users\Administrator\Desktop\TF2-Demo-Player-Portable.zip`，1982195 B，sha256 `af7de32180616337fb483ff241b6c945dee79b134da508ea3c7480a94aabeaa8`，条目 8 个（exe 4213760 / identity 449 / LICENSE 35149 / README 4287 / RELEASE-NOTES 11614 / THIRD-PARTY-NOTICES 2274 / VERSION 665 / run.bat 852）。压缩包的 sha 与大小随包内 RELEASE-NOTES 自身改写而变，最后一次改完重打完才是上表这两个数。
> - **仍未做**（与上一轮相同，不因打包而改变）：`verify-all` 43 步与 `verify-release` 21 步全链按 `OWNER-RULING-2026-12-02.md` 第 5 条延后。2026-12-04 晚已补上「工作区五轨与逐条复查状态机」与「D2D 转默认」两项，见下条。
> **2026-12-04 18:00 D2D 转默认 + 工作区五轨/逐条复查接线，便携包随 `c6966ad3` 重打（收尾）**：
> - **源码**：`7abbf2ed` **feat(ui): draw the five timeline tracks and step-through review in the D2D shell**（14 files，+1234/-70：native/include/{native_ui.h,timeline_hud.h,ui_d2d.h}、native/src/{demo_session.cpp,main.cpp,main_cli.h,main_hud.cpp,main_hud.h,main_internal.h,timeline_hud.cpp,ui_d2d.cpp}、native/tools/d2d_shell_probe.cpp、`idle-spin-check.sh`、`third-person-weapon-check.sh`）+ `c6966ad3` **test(evidence): re-run the timeline, HUD, weapon and class-pixels gates against the new shell**（337 files）。提交后 `git status --porcelain | grep -v '^??'` 为空。
> - **D2D 默认**：`resolveShellMode`（`native/src/ui_d2d.cpp:171-198`）无 UI 开关时返回 D2D，reason `d2d-default`；`--ui-shell-legacy`/`--ui-shell-d2d off` 仍进旧壳；`--ui-shell-d2d on` + `--ui-shell-legacy` 判冲突 exit 13；`--hidden-window` 或任一 `--capture*` 一律 LegacyWin32（reason `scripted`/`scripted-default`），采集链不受影响。`idle-spin-check.sh` 的 `run_sample()` 因此显式加 `--hidden-window`。
> - **工作区补齐**：底部五轨（异常泳道/事件格/提示格/存在曲线/视角切换）由 `composeTimelineStrip` 出几何、D2D 平移进 `layout.strip` 后逐图元画；F12 逐条复查横幅（五个按钮）由 `composeReviewOverlay` 出几何、点击派发到 `TimelineReviewMachine`；右侧玩家面板点行跟随；播放头点击按 `serverToEntryOffset` 换算播放 tick。数据由 `main.cpp` 经五个新 `D2dRuntimeCallbacks`（`workspaceData`/`seekTick`/`followEntity`/`reviewAction`/`toggleReview`）每帧喂入（`tf2_core` 够不到产品侧 `main_hud.cpp` 的匿名命名空间状态）。
> - **验证**：`d2d_shell_probe --self-test` **PASS 352 checks**、`--smoke` **PASS 21 checks / 2 frames**；六门禁单跑全绿 —— `match-timeline-check.sh`（product offset == probe offset = 10319，rounds=2 kills=248 anomalies=32）、`review-workspace-check.sh`（186 断言）、`hud-check.sh`（200% 缩放 region 138880、区外 0）、`build-identity-check.sh`（222 断言，head=7db18e76）、`idle-spin-check.sh`、`camera-ui-check.sh`。教训：`build-identity-check.sh` 会做 clean full build，**不可与其他构建型门禁并发**（并发跑出 `assertions=222 red=14` 的假红）。
> - **重钉四步全绿**：`class-pixels-check.sh` PASS（四职业 16 帧重抓）→ `propose-class-pixel-refresh.py --apply` APPLIED (4 classes)（exe `8fbb22f4…`→`3dbc43c7…`、git_head `4292fb88…`→`7db18e76…`、native_tree `561824bb…`→`7ef91ac3…`）→ `pin-provenance-check.sh` PASS (84 assertions) → `third-person-weapon-check.sh` PASS。
> - **修掉的 T83 缺陷**：该门禁的捕获行此前只 export `TF2_NATIVE_WINDOW_SIZE`、不带 `--window-size`，而产品只在 `--window-size` 缺席时读该变量——于是每个类**第一张 attached 捕获**跑进未钉尺寸的 2560x1417 窗口（`aspect=1.806634`），与其余 1264x681（`aspect=1.856094`）的帧比对被判「渲染不确定」。同仓 `minimap-hud-check.sh:155-165`（2026-11-23）与 `outline-check.sh:1550-1556`（2026-11-07）踩过同一个坑。修法：启动行显式 `--window-size 1280x720`（只有它会把 `g_windowSizePinned` 置真，让 `WM_DPICHANGED` 拒绝系统建议 rect）、summary 增 `frame: size=WxH pinned=1280x720`、每类先断言五张帧同为 `1264x681` 再判相位、尺寸不符在同一相位预算内重试，汇总行增 `frame-size=`。
> - **便携包**：`native/build-nmake/tf2_demo_native.exe`（4236800 B，`3dbc43c772bf96a2d3d76b42917734bf54b1b93cbdf959d2bcf3da29af00fc9d`）+ 侧车（`content=d5e39fe8…` `binding=carried`、`sourceTree=c6966ad3adb2`、`dirtyTracked=0`、`buildUtc=2026-12-04T09:57:38Z`）复制进 `C:\Users\Administrator\Desktop\TF2-Demo-Player-Portable\`；`LICENSE`/`THIRD-PARTY-NOTICES.md` 与仓库同名文件同步，`RELEASE-NOTES.md` = 发布说明全文（16101 B，新增 §1f），`README.md` 包专用版重写为「启动窗口 / 工作区（Direct2D，v0.1.0 默认）」（4756 B）。包内**不留** `settings.ini`/`ui.ini`。
> - **冒烟（包目录内实测）**：`--version` → `0.1.0 / versionCode=100 / identity=sidecar / sourceTree=c6966ad3adb2`；钉窗采集（`--window-size 1280x720`，tick 64161，speed 8）`rc=0`、trace `window: created outer=1280x720 client=1264x681 pinned=1` + `gpu: world debug view=textured` + `capture: armed requested=64161 frame_tick=64161`；**不带给任何 UI 开关**的启动 `rc=0`，trace `ui: shell mode=d2d switch=d2d-default size=940x640`、`window: created outer=1920x1080 client=940x640`、`analysis: d2d open relaunch`（缺省即 D2D，符合预期）。
> - **帧高 661 的来历（已实测）**：第一遍冒烟不带 `--ui-shell`，采集帧出 **1264x661**；补 `--ui-shell off` 复跑同一 argv 得 **1264x681**，两次 trace 都是 `client=1264x681 pinned=1`。差的 20px 是旧 Win32 外壳的菜单/工具条占走客户区——正是 `idle-spin-check.sh` 与家族 pin 一律加 `--ui-shell off` 的原因（与 §409 行「Win32 外壳使客户区少 20px，复现帧 1264×661（登记 681）」同源）。包里冒烟只证明包能跑，不作为像素基线。
> - **最终包的读数**：侧车在 `d08ba842`（记录 `sourceTree=d08ba8424f1c`、`buildUtc=2026-12-04T10:08:05Z`、`content=d5e39fe8…` `binding=carried`、`dirtyTracked=0`）重生成后复制进包；包内 `--version` → `sourceTree=d08ba8424f1c`；钉窗采集（`--window-size 1280x720 --ui-shell off`，tick 64161，speed 8）`rc=0`、出帧 **1264x681 / 2582406 B**——与四职业 pin 登记的客户区几何逐字节同尺寸。
> - **zip**：`Compress-Archive -Force` → `C:\Users\Administrator\Desktop\TF2-Demo-Player-Portable.zip`，**1993859 B**，sha256 `8d0b4e92103c8888917967aa579ce8cd7b74e92bed7138e1b223c0519952f631`，条目 8 个（exe 4236800 / identity 449 / LICENSE 35149 / README 4756 / RELEASE-NOTES 16914 / THIRD-PARTY-NOTICES 2274 / VERSION 665 / run.bat 852）；解压到临时目录复跑 `--version` 与钉窗采集均同前（`rc=0`、帧 1264x681）。
> - **关于侧车与台账的一步时差**：侧车记的 `sourceTree` 是包内源码树的那次提交（`d08ba842`）；本条目追加读数后还会多一次只改台账的 docs 提交，会让 HEAD 比侧车记的树多一步。exe 字节（`3dbc43c7…`）与 `sourceContent`（`d5e39fe8…`）不受影响——重跑 `tf2_identity` 只会改写 `sourceTree`/`buildUtc`，追这个尾巴只会让压缩包 sha 每轮都变，故就此打住并如实记下。
> - **仍未做**：`verify-all` 43 步与 `verify-release` 21 步全链按 `OWNER-RULING-2026-12-02.md` 第 5 条延后；M2/M3 需所有者确认，M4/M5 需第二台 Windows。
> - **2026-12-04 19:00 打开录像直接进工作区 + 顶栏「← 启动器」（owner 报缺陷后修复）**：
>   - **报的缺陷**（owner 原话）：「点demo导入选择demo后，确实解析了文件，也听到了开始的声音，但是没有工作区画面」。根因取证：`d2dOpenDemoPath`（`native/src/main.cpp:3081-3122`）**不原地进工作区**，它拼 `"<exe>" --demo "<path>"` 用 `CreateProcessW` 起新进程再 `PostMessageW(g_productWindow, WM_CLOSE)` 关掉自己；新进程 `ShellStage` 从 `Startup` 起（`native/src/ui_d2d.cpp:875`），而进工作区的唯一入口是 `ShellEvent::ActivateRow`（`ui_d2d.cpp:642`），只在点异常行且 `activateRow` 返回 true 时触发。故开档后用户看到的是「又一次启动器」，录像在背后播。复现 trace（`--demo` 直启）：全 trace 无 `d2d: stage=workspace`、`grep -ac workspace` = 0，而 `analysis: motion anomalies=32`/`results rows=138` 全正常——数据侧好，呈现侧卡在 Startup。设计文档 §6 第 3 步的契约本来就是「异常行→工作区」，「开档即进工作区」从未实现过。
>   - **修法**：`draw()` 在选 stage 前读一帧 `snapshot`，`snapshot.screen == UiScreen::Player && !snapshot.demoPath.empty()` 即进 `ShellStage::Workspace`（新增 `ShellEvent::SessionOpen`）。**不新增回调、不新增 `D2dWorkspaceInput` 字段**——判据用的就是产品自己的状态（`confirmImport()` 置 `screen_ = UiScreen::Player`）。`ImportReview`（分析完未确认）不进工作区。新增 `launcherPinned` latch：Esc / 顶栏按钮 / 换录像三处置位或清位，否则 `UiScreen::Player` 会每帧把外壳拽回工作区。
>   - **顶栏按钮**：`computeWorkspaceLayout` 在 bar 右端切 `layout.returnButton`（`kWorkspaceReturnButtonWidth = 96` DIPs、`kWorkspaceReturnButtonGap = 12`），title/status/hint 改按扣掉按钮后的宽度分配，按钮永不压 hint；`hitTestWorkspace` 最先前判它（`D2dWorkspaceHitKind::ReturnButton`），点击走 `ShellEvent::ReturnToStartup`，与 Esc 同一条路。
>   - **验证**：`d2d_shell_probe --self-test` **PASS 352**；`--smoke` **PASS 32 checks / 4 frames**（空壳停在启动器 → 置 Player+demoPath 后不点任何东西就进工作区 → 点按钮回启动器 → 下一帧仍是启动器 → 点异常行再进 → F12 → 点播放头 → 点玩家行 → Esc 回启动器 → 下一帧仍是启动器）。smoke 摘要行里的 `frames=` 原先是字面量 2，现改为实测 `g_smokeFrames`。真实产品 `--demo` trace：`d2d: prepresent call=1 stage=startup` → `call=2 stage=workspace` + `d2d: stage=workspace`；窗口截图（956x679，`--demo` 后 85 秒抓）确认顶栏右侧「← 启动器」、底部五轨（R1–R5 + 击杀/提示/曲线/视角切换）、右侧玩家面板（RED/BLU、血量）俱全，画面里 snakewater 地图在播。
>   - **提交**：`24e3d72e` **feat(ui): enter the workspace when a demo loads, and give the bar a way back**（`native/include/ui_d2d.h`、`native/src/ui_d2d.cpp`、`native/tools/d2d_shell_probe.cpp`、发布说明 §1g）；`052a3866` **test(evidence)**（`player-animation-pixels.sh` 复跑产物，PASS：`MASK pixels=260164 of 835504 (31.14%)`、`animation-off vs animated over mask: differ=5045 (63.61%)`、`SCENERY vs animated differ=420 (0.17%)`）。
>   - **exe/侧车**：exe `a48ca02a…`（4236800 B）、侧车 `sourceTree=052a3866a3c1`、`dirtyTracked=0`、`buildUtc=2026-12-04T10:56:34Z`。

> - **T83 复跑（12-04 首轮）**（`third-person-weapon-check.sh`，吃同一份 targets.txt）：四类 **4/4 `WEAPON-PIXELS=PASS`**，`cases=4 phase-pinned=4 attached-deterministic=4 off-is-baseline=4 attach-row=4 refused-row=0 weapon-pixels=4` → **`THIRD-PERSON-WEAPON=PASS`**；scout 新身体 `BODY id=59 ent=3 scout.mdl pixels=3485`、`WEAPON ids=[60] pixels=251`、`HAND centreShareFromTop=0.356`、`HOLDPOINT source=attachment bone=23 boneAt=3.8,-1.4,43.7 driftFromBone=0.00`；三条负控（N1 off 帧喂检查器、N2 attach id 改写成身体 id、N3 `--player-weapon-attach bogus` 退出 13 且不写帧）全按预期红。✓

> **2026-12-05 功能拆分提交、同帧 A/B 验收与副武器漏画修复**：
> - **功能提交拆分**（基于 `21b05426`，按功能拆分为 7 个独立编译通过的提交，合并后 `native/` 与验收版逐字节一致）：
>   1. `57d3c547` `feat(audio): mount base hl2 sound archive fallback and log resolution stats`
>   2. `f9b69009` `feat(memory): add LowMemory quality preset, disk entity archive, and compact BSP/VTF`
>   3. `8a112048` `feat(ui): wire D2D workspace controls, viewport inset, and FreeLook/ThirdPerson camera`
>   4. `0e354578` `feat(anim): use authored gait timing, matching grip, observed viewmodel, and players-only interp`
>   5. `982e7956` `feat(visibility): add opt-in --death-visibility and --hide-ragdolls switches (default off)`
>   6. `29de02f1` `fix(weapons): hide EF_NODRAW, carried, and stale weapon slots from standalone draw`
>   7. `8fbcb5ed` `feat(projectiles): add opt-in --projectile-models capture and render path (default off)`
> - **保留现有 `alpha`/`beta` pin 与逐项 A/B 验收（`cp_snakewater_final1.dem`）**：
>   - **投射物 (`--projectile-models off|on`, `pb=26..48` & `245..260`)**：维持默认 `off`。实测 3 项差异：(1) 缺客户端 `0.2s`（火箭）/ `0.1s`（粘弹/榴弹）初始隐藏，`pb=27` 发射当帧即悬空出现（`changed_px=378`）；(2) `w_rocket.mdl` 未经骨骼绑定、`sample.matrix` 第 0 列对齐初速度而模型鼻尖沿局部 `-Y`，视觉旋转偏移 `90°`；(3) 绘制仅取 `sampleTick <= sceneTick` 最后一笔、无快照间插值。粘弹 `ent=559` 空中旋转与 `ent=194` 贴墙后固定符合预期。
>   - **死亡可见性 (`--death-visibility off|on`, `--hide-ragdolls off|on`)**：维持默认 `off` 以保持现有基线。实测 `p11` 于死亡 tick `pb=2453 / st=12773` 立即隐藏玩家与手持武器（`changed_px=278`）；`p2`/`p7`/`p10` 于重生 tick `pb=333 / st=10653` 立即恢复显示并重建 `weaponAttach`；该窗口无 `CTFRagdoll` 进入 `drawCandidates`（`0` px 差）。
>   - **副武器 / 旧武器槽漏画修复 (`29de02f1`)**：复现定位到 `drawCandidates` 原先未对 `playerWeaponAttachEnabled` 路径过滤 `EF_NODRAW (0x20)`、`m_iState == 1/2`、无 `m_fEffects` 槽、含有效持有者的 `EF_BONEMERGE (0x01)` 及复用为投射物的旧槽（如 `ent=633`），导致原点 `(0,0,0)` 堆叠与死亡后残影；修复后原点堆叠与旧槽幽灵消失，切枪仅见当前手持武器，真实 `CTFDroppedWeapon`（`ent=559`、`ent=595`）保留可见。
> - **最终提交 `8fbcb5ed` 实测门禁与冒烟结果**：
>   - 构建 12 个目标（`build-target.sh`）：`rc=0`；独立探针 `d2d_shell_probe --self-test`（`PASS checks=406`）、`--smoke`（`PASS checks=32 frames=4`）、`animation_move_blend_probe`（`A8-MOVE-BLEND=PASS`）、`entity_dormant_probe --self-test`（`SELF-TEST OK: 94 assertions`）、`material_coverage_probe --self-test`（`VTF-AUTHORED-MIP=PASS`）全部 `rc=0`。
>   - `verify-fast.sh --no-build` → `VERIFY-FAST=PASS (assertions_ok=43, gate_registry=PASS)`；`tools/warn-check.sh` → `WARN-GATE=PASS new=0 fixed=0 same=0`（`tus=196`）。
>   - `a8-move-blend-check.sh` → `OK D family alpha SAME (68fc0c59ea909d147c2392932018afdff0f4c711d62ce7bd2951e6a29801d82b)`（既有 `beta` 漂移仍在：`got=a21079ff... want=4dc4f051...`、`A8-MOVE-BLEND=FAIL rc=1`）。
>   - `third-person-weapon-check.sh --unlocked` → **`THIRD-PERSON-WEAPON=PASS`**（4 职业 `WEAPON-PIXELS=PASS`、`off-is-baseline=4`、`attached-deterministic=4`、`N1..N3` 负控正常触发）。
>   - `player-animation-check.sh` 原缺少 `assert_ne`，现用已有 `assert_eq` 检查 `delta=1`。定向负控拒绝 `0` 和缺字段，整门静音复跑 `rc=0`、`BINARY-FRESH=1`，9 个职业的 delta 断言均通过（`.scratch/t117-followup-XsBqDN/animation.log`）。
>   - `beta` 对拍：历史发布 exe `3dbc43c7…` 与 `8fbcb5ed` 构建用同一现行 A8 命令均得到 `a21079ff…`。旧包去掉 `--player-weapon-attach off` 后为 `91818155…`，仍未重现登记的 `4dc4f051…`；保持基准，追查登记帧捕获配置（`.scratch/t117-beta-compare-PFe7r8/run.log`、`.scratch/t117-beta-config-DXdI2C/run.log`）。
>   - 低内存静音截帧到 tick 4500，进程 `rc=0`，26.2 秒采样 13 次，工作集峰值 686.3 MiB，采样私有内存最高 984.8 MiB（`.scratch/t117-memory-20261205-131153/samples.csv`）。200 MB 未达标，长时间顺播的内存稳定性待验。
>   - `--quality low-memory` Snakewater `tick=1500` 冒烟：`rc=0`，`history: archive diskWrites=293 writeFallbacks=0 retained=96`、`audio: base archive mounted=1 name=hl2_sound_misc_dir.vpk`、`map: runtime BSP originalBytes=59590420 retainedBytes=21123993`。

## 19. 12-07第三批截图问题核实（9张截图，4个只读子智能体并行核查+本轮亲自核查，均未执行任何命令）

> 用户贴出9张截图提出约15条问题，按置信度分组：
>
> **已确认是真实实现缺陷（bug）：**
> 1. **狙击手蹲姿瞄准/开火时人物扭成一团**：根因是手势层（A12 gesture layer，`--gesture-layer`默认on）的攻击/装填动作覆盖层（`request.action`，来自`choosePlayerActionSequence(..., AttackPrimary, ...)`）**从不检查蹲姿**（`gestureClipFor`只按activity选clip，`choice.attackPrimary`是单一固定序列，不区分`gestureContext.ducked`），而这个覆盖层是以**叠加/delta方式**铺在状态层（T84 crouch/crouchwalk，main.cpp:19710-19780）已选好的蹲姿base pose之上（`animation_binding.cpp`约1310-1370行，`applyAnimationOverlay`权重1.0，不是互斥选择）。对比：瞄准用的additive pose-grid layer（`choice.aimIdle/aimMoving`，`chooseAimMatrixSequence`明确排除"crouch"标签的序列）在`!driveLayerApplied`时才提交（main.cpp:19846附近），即蹲姿时该层已知会被正确抑制——但攻击/装填覆盖层没有同样的互斥检查，这是两套机制不对称造成的漏网之鱼。另外确认`sniperZoomed`（main.cpp约23089-23106行计算）只喂给`renderer.setSniperZoomed`（第一人称镜头效果），**从未传入`GestureContext.zoomed`**，第三人称身体姿态完全不知道玩家在瞄镜。
> 1b. **【已修复 2026-12-07，commit 05baae50（分支合入 02d2d9fe）】** 蹲姿开火改按蹲姿族取 clip：`choosePlayerActionSequence(..., bool crouched = false)` 在蹲姿时排除 swim 候选、crouch `+40`、stand/standing `−20`（[S] `_refs/TeamFortress2/tf2_src/game/shared/tf/tf_playeranimstate.cpp:939-941`、`Multiplayer/multiplayer_animstate.cpp:174-201`；[DA] `evidence/t62-matrix/pose-families/scout-sequences.txt:11-24`、`heavy-sequences.txt:138-145`）；`main.cpp` 每模型额外解析 `choice.attackPrimaryCrouched`/`reloadStartCrouched`/`reloadLoopCrouched`/`reloadEndCrouched`（仅 `--gesture-layer` 下，层关闭时一行代码都不执行、不打印、不打分），`gestureClipFor(activity, stance)` 按 `gestureIntent.stance` 取蹲族，该模型无蹲族 clip 时回退站姿，故任何表都不会变成"无手势"。产品实测（`autorecord_2026-06-16_21-42-44.dem`、`--gesture-layer on`、tick 44422.6、host lock 下重建 `tf2_demo_native` exit 0）：`anim: gesture-pick model=models/player/sniper.mdl attackCrouchSeq=12 attackCrouchLabel=AttackCrouch_PRIMARY reloadStartCrouchSeq=32 reloadStartCrouchLabel=layer_reload_standing_arms_SECONDARY reloadLoopCrouchSeq=-1 reloadEndCrouchSeq=-1` —— 攻击已取蹲姿条（本条修复生效）；装填仍选到站姿 layer 条（该池里站姿 layer 150 分 > 蹲姿 140 分），已在 task-5 跟进并附同一行的产品证据。**本条未覆盖的部分**：`sniperZoomed` 仍未传入 `GestureContext.zoomed`（采样点在每实体 gesture 构造之后，需前移，另案）；"站立瞄准姿态缺失"（第 2 条）与"机枪 windup"（第 3 条）不在本条。
> 1c. **【已补 2026-12-07（w5-stance，分支 task/gesture-stance）】** 本条修掉"蹲姿开火选错层"之后还剩一处同类缺陷：**蹲姿装填仍会选到站立层 clip**（`layer_reload_standing_arms_primary_start`，层条 40+20+10+20+80−20=150 压过蹲姿条 20+80−20+40=120），因为 `chooseSequenceByNeedles` 本身不认识 stance。修法是在调用点按 stance 过滤候选（蹲姿剔除 stand/standing 族，选不到才回落），并给 PREFIRE needle 加同样的 stance 守卫。实测同池同调用只换 header：蹲姿 reload `seq=0 layer_reload_standing_arms_primary_start` → `seq=1 PRIMARY_crouch_reload_start`，站姿 reload 与两姿态 attack 全部不变。`A12-GESTURE-SELFTEST=PASS` 109→117 checks，两条变异（`crouch_filter`/`prefire_stance`）都 rc=1 且源码逐字节还原；门禁 D 段 alpha/beta/off-alpha 三红是自 `d2f6c013`/`0ba34378` 起的既有基线（那时手势层尚未接线），不是本条引入。产品侧接线 = `docs/proposals/gesture-stance-main-cpp.patch`（3 hunk），已在 merge-all 落地并 `BUILD_RC=0`。
> 1d. **【已交付 2026-12-08（§19.2，w13-aim，commit `596996ac`，已合入 `task/merge-all` `b9317b19`）】** 1b 里"另案"的 `sniperZoomed` 采样点已前移并接进手势层，同时补上狙击手专属的开镜（deployed）攻击族。做法：① HUD 块里那段 inline 采样提成匿名命名空间的 `spectateZoomedBody()`（predicate/limit/upper_bound 逐字不变，`setSniperZoomed` 与十字线答案不变），手势层**不**调它，而是按 [S] `tf_playeranimstate.cpp:920` 的口径读每实体 `TF_COND_ZOOMED`（`g_gameplayFxReading` 的 cond 位，索引 1）+ 持械类名 ∈ {`CTFSniperRifle`,`_Classic`,`_Decap`,`CTFCompoundBow`}；② `choosePlayerActionSequence` 增加**只在 deployed==true 生效**的入族旁路（`attackstand_Primary_deployed_fire` 首词是 attackstand，整词 token 匹配不到）与 `+80` 打分，并在 `+80` 前加站姿过滤——**不加过滤时 `AttackCrouch_PRIMARY_DEPLOYED` 以 40+20+80=140 压过站姿行 100，会把蹲姿 clip 塞给站着的人**（T119 同族，本轮自查发现并修掉）。**只有狙击手**：其余八职业 deployed 行要么是身体姿态族（heavy/pyro 的 `crouch_/stand_deployed_PRIMARY`）、要么是步哨（engineer 的 `*_BUILDING_DEPLOYED`）、要么不存在（demo/medic/scout/soldier/spy 零 deployed 行），逐职业行号见报告。**证据**：`A12-GESTURE-SELFTEST=PASS` 138 条（+58）；`A12-GESTURE-LAYER=PASS` 含 9 个变异全红、**alpha/beta 两个 pin 逐字节不变**、`--gesture-layer off` 仍复现 alpha pin、F 段在真实录像 pl_upward_f12 tick 14153 上取得 `rule=tf-primary-sniper-deployed zoomed=1 sniper=1 deployed=1 weapon=CTFSniperRifle stance=stand seq=22 seqLabel=attackstand_Primary_deployed_fire` 3 条，并在**同一张 trace** 里有 4 条未开镜的 `rule=attack-primary … seqLabel=AttackStand_PRIMARY` 作对照。报告 `docs/reports/S19.2-SNIPER-DEPLOYED-GESTURE-2026-12-08.md`。**未做**：reload 的 deployed 族（[S] 无路由）、身体姿态半边（ACT_MP_DEPLOYED，另一任务）、像素 pin（deployed 的效果是换 clip，最小可区分证据是逐事件 trace）。
> 2. **站立瞄准动作缺失**：确认没有任何"举枪瞄准"专属姿态选择逻辑。`aimIdle`/`aimMoving`只是按视角-身体朝向夹角驱动的通用additive转体层（任何职业转头都会触发同样的层），不读zoom/aim状态；`choosePlayerActionSequence`的`AttackPrimary`分支只按"attack/stand/primary"token打分，从不区分蹲/站或瞄准与否。即：引擎层面没有为"举枪瞄准"这个动作状态单独建过模。
> 3. **Heavy预热（windup）第三人称不显示**：`GestureContext.minigun`字段在`animation_gesture.h:232`声明，但**全仓库搜索确认它从未被赋值、从未被读取**——纯死字段。`gameplay_effects.cpp`只处理`CTFPlayer`/`CWeaponMedigun`/`CTFFlameThrower`三类，没有`CTFMinigun`的`m_iWeaponState`（windup=1）分支；`animation_move_blend.h:43`提到的"minigun hold"只是引用官方Source行为的说明性注释，不是本仓库的实现。第一人称viewmodel侧同样零命中。结论：这是从未实现的功能缺口，不是回归。
> 4. **Heavy拳套类近战武器（GRU/拳套）显示异常**：全仓库搜索确认代码里**没有任何武器类型/子类概念**（无melee、无glove特殊分支）。所有武器（含拳套）走同一套"静态刚体挂在手臂`weapon_bone`attachment上"的通用逻辑（`viewmodel.h`+`native_renderer_viewmodel.cpp`）。这套设计对"手持"武器（枪、剑、球棒）合理，但拳套类武器在真实TF2里是贴在手上随手臂骨骼形变的，不是刚体悬挂件，天然会出现截图里"拳套浮在手臂前方、不跟手"的错位。
> 5. **狙击枪栓（用户称"awp枪栓"）错位**：全仓库对"bolt"的搜索只命中投射物类名（`CTFProjectile_HealingBolt`等），没有枪栓专属代码。`c_sniperrifle`模型本身被核实**完全没有命名attachment**（`attachment=-`），只能用模型原点挂接，整支枪（含枪栓）当单一刚体处理。结论：不存在"枪栓bug"，错位（如果真实存在）只能归因于整支武器的挂接原点精度，而非某个子部件单独出了问题。
> 6. **天空盒缺失**：`--world-sky-3d`**默认关闭**（main.cpp:6412-6415注释明确"off is the default"），且已知即便手动开启，在snakewater地图上实测census显示`enabled=1 present=1 cluster=N vertices=0`（main.cpp约12917-12919行开发注释，T105/2026-11-23添加，之后未见任何修复记录）——即集群裁剪的几何筛选在这张地图上找不到任何匹配三角形，是个已知但从未关闭的验收缺口。
> 　**【更正 2026-12-08】** 原因判断方向错了：不是 cluster 筛选找不到三角形，而是天空面的三角形从来不进 `map.triangles`，渲染端却只筛 `map.triangles`（§27.2 第6条，`S18.8-SKY3D-2026-12-08.md`）。已确诊，未修。
>
> **机制存在、未决定是否生效（需用户/F本机验证）：**
> 7. **卷帘门（rolling door/动态brush）错位**：`main.cpp:1045-1056` 的`dynamicBrushRotationRows`构建的旋转矩阵公式本身与Source引擎`AngleMatrix`逐项核对**完全一致**（无轴混淆）；但写回`rows[]`数组时使用的行排列（`rows[1]=m02; rows[2]=m01`等，列1/2互换）和`buildEntityModelInstanceRows`（给**studio模型**做Y-up→Z-up转换用的permutation）是同一种排列方式。该函数自己的注释写着"产出`buildEntityModelInstanceRows`给source model space生成的同一套旋转行"——即这个排列是**作者刻意为之**，理由是"世界通道按这个格式组合"，不是明显的抄错代码。但BSP brush几何本身并不是Y-up的studio model space，这个排列是否真的适配世界通道的组合方式，**仅靠读代码无法100%确认，需要挑一个已知会转动/平移的卷帘门/电梯类实体，在已知tick上实测旋转方向是否正确**才能坐实是否是bug。这是本批里"最值得优先上机验证"的一条。
> 　**【更正 2026-12-08】** 已实测确认是真 bug 并已修复：动态 brush 路径的列置换让门"躺倒"（pl_upward tick 1200 的 func_door，修前半长在 Y、修后在 Z），`74be59fe`+`40db6ac8`，`DYNAMIC-BRUSH-ROTATION=PASS checks=40`。交互回放已由 `358895cb` 默认开启动态 brush，显式 `off` 仍可用于对照。
> 8. **地板黑块**：已知"detail图层故意填充纯黑，正常流程不会被采样到"的`+0.5`四舍五入修复点，核实确实有3处（main.cpp/`native_renderer_shaders.cpp`约464/571/604行，全部在同一个世界像素着色器函数内），没找到第4处遗漏点；且核实**地板和墙面材质走的是完全相同的着色器路径**（没有按朝向区分的分支）。结论：黑块更可能是"某些特定材质（比如地形混合/位移贴图类）踩到了三处修复都没覆盖到的边界情况"，而不是"地板专属代码没修"——需要具体地图+材质名才能继续定位。
>
> **确认代码本身没问题，是认知或理解问题：**
> 9. **墙面/地板材质UV"被拉长"**：逐行核对了`bsp_map.cpp`里`texinfo`72字节结构体的内存布局（textureVecs/lightmapVecs/flags/texdata偏移量）、UV仿射变换公式、以及`native_renderer_world.cpp`里除以材质真实宽高（非固定512或1/4假设）的归一化步骤——**与tf2_src官方`BuildTexCoord`公式逐项比对完全一致，没有发现UV计算bug**。贴图UV和光照贴图UV（lightmapVecs）确认是两套独立数据、没有互相误用。如果确实视觉上看到拉伸，下一步需要具体地图名+墙/地板材质名才能继续排查（候选方向：贴图集/atlas打包时是否保持了原始宽高比，这是UV公式之外唯一还没查的环节）。
> 10. **Engineer建筑物（哨戒枪/医疗箱/传送门）不显示**：`skinnedEntityKindForClass("CObjectSentrygun")`确认归类为`Prop`，且核实这个分类器**只用于动画相位/站姿追踪，从未被用来做渲染层的可见性过滤**——整个main.cpp渲染主循环没有任何按class名字排除实体的代码。结论：代码路径上没有发现"建筑物被过滤掉"的证据，如果用户demo里确实没看到建筑物，更可能是具体那个录像片段里确实没有建筑物在视野内，或需要trace日志确认具体某条demo的实际绘制情况。
> 11. **"这里为什么会有控制点"**：全仓库搜索"CAPTURE POINT"字符串**零命中**——播放器自己不会绘制这个HUD文字/标签。命中的是`models/effects/cappoint*`模型路径，这是TF2地图自带的美术资产（标牌道具模型，地图设计师在血包/弹药盒旁边摆放的指示牌，模型材质上贴着"CAPTURE POINT"字样），由普通的联网prop渲染路径画出来，和真正的control_point逻辑实体是完全独立的两个对象。**这不是bug**，是地图本身在那个位置放了一个美术摆件。
> 12. **帽子/鞋子/衣服穿模（饰品未隐藏原身体部位）**：`wearable_instance.cpp/.h`确认只负责"该画哪个饰品模型"，从不接触玩家自身模型。但`main.cpp:18884-18919`确实读取了玩家自身`m_nBody`netprop并用于bodygroup筛选——这正是TF2真实隐藏默认帽子/头发的机制（服务端按装备物品置位`m_nBody`对应比特）。问题在于代码自己的注释承认："demo里的玩家m_nBody全部读到0，非零分支从未在真实录像数据上被验证过生效"。即：机制存在、理解正确，但从未被证明真的在实机demo上起作用——需要挑一个已知戴了会隐藏默认部件的饰品（比如挡住头发的帽子）的demo，实测`m_nBody`是否真的非0、筛选是否真的生效。
> 12b. **蹲下后保持很久/snakewater医生POV视角感觉一直蹲着、scout蹲姿视角但移速说明在站立跑**：核实蹲姿默认读取路径是`readPlayerDriveSignals`→`entityFieldCache.fields(entityIndex)`（main.cpp:17842-17857），这是按tick推进读取"demo里最后一次网络更新的值"，架构上应该忠实反映录像里真实的`m_bDucked`变化，不依赖`--tick-phase-pure`（默认关闭的诊断开关）。此前怀疑过的"R-D26-SNAPSHOT-1 Checkpoint陈旧读数"机制经核实**只在显式传入`--tick-phase-pure`时才生效**（main.cpp:5916/6256，默认false），不是默认路径的根因，之前的怀疑需要撤回。结论：默认路径本身没发现读取逻辑bug；"一直蹲着"可能是demo里玩家真的按住蹲键很久（忠实还原），也可能是`entityFieldCache`在被跟随/观察的POV目标身上有更新时序问题——**仅靠读代码无法区分这两种可能**，需要F本机对snakewater那段medic POV跑一次trace（代码里已有现成的`anim: state ent=%d tick=%d ... ducked=%d ducking=%d ducktime=%.1f`跟踪行，main.cpp:19809附近），把该entity across tick的真实ducked读数贴出来，才能判断是录像真实如此还是读取确实卡住了。
> 　**【更正 2026-12-08】** 已确诊（§27.2 第7条，`S19.8-CROUCH-POV-2026-12-08.md`）：不是录像真实如此，也不是解码坏，是实体历史保留量太小（每 8 个 checkpoint 清表、archive 只留 96 个快照），读到的是十几秒前的旧快照。越界读数被标成"精确"的问题已修（`3d79fd81`）；保留量 96→512 未定。
>
> **UI/性能类（非渲染bug）：**
> 13. **逐帧播放**：**已经存在**，main_ui.cpp:439-441的"< Tick"/"Tick >"按钮就是逐帧步进（`StepBackward`/`StepForward`），不是缺口。
> 14. **倍速播放**：底层`g_playback.speed`已完整打通（`+`/`-`热键、CLI参数、显示字段全齐），**只缺一个可点击的UI按钮**——main_ui.cpp里连"speed/0.5x/2x"这类字符串都没有，只有热键，照`make()`lambda模式加一组按钮复用现成逻辑即可，工作量很小。
> 14b. **【已修复 2026-12-07（w7-speed，分支 task/speed-buttons）】** 工作区播放控制列新增 0.5x/1x/2x 按钮（`ui_d2d.h`/`ui_d2d.cpp`）；按钮只发步长 factor，产品侧 `std::clamp(g_playback.speed * factor, 0.125, 8.0)` 走 `applyPlaybackRequest` → `tf2::native::PlaybackControl` 的 `SetSpeed`，与 `main.cpp:4929/4937` 的 ± 热键和播放菜单同一条写入路径；shell 不自持速度值，只画 readings 回传的速度。证据：`D2D-SHELL-GATE=PASS checks=551`，新臂 `checkWorkspaceSpeedButtons` 经 `D2dShellRuntime::handleMessage` 发真实 WM_LBUTTONDOWN/UP，断言 1x 一秒 66–67 tick、2x≈2 倍、慢速回基线；变异 `hit.index != pressedSpeed` → `D2D-SHELL=FAIL failures=4`、gate rc=1，还原后 `ui_d2d.cpp` 与变异前逐字节一致。产品侧接线 = `docs/proposals/speed-button-main-cpp.patch`（+42），已在 merge-all 落地并 `BUILD_RC=0`，合并树上复跑仍 `PASS checks=551`。
> 15. **帧率现状与60帧目标**：12-07性能优化文档记录的实测数字是完整第一人称画面59.9ms（中位数）~101.7ms，换算约10~17fps，离60fps目标差3.5~6倍；文档本身没有给出"优化完成后预计能到多少fps"的量化承诺，只排了P0-1/P0-2/P1-1/P1-2/P2几项优化任务，能到多少帧要等那批做完实测才知道。
>
> **背景信息（不是bug，是理解用户诉求用）：**
> 16. **用户TF2本身用的画质配置**：核实`tf/cfg/overrides/setup_hook.cfg`为`preset=low`（mastercomfig低预设），叠加`modules.cfg`覆写（`lighting=medium shading=low phong=off shadows=off lod=low characters=high outlines=off`）和历史遗留的`maxframes.cfg`/`codex_overrides.cfg`（Comanglia竞技向极限精简配置：关闭法线贴图/高光/lightwarp/阴影/3D天空盒`r_3dsky 0`、贴图mipmap降2级`mat_picmip 2`，但保留角色面部表情`r_eyes/r_flex/r_teeth`）。**重要提醒**：本播放器完全不读取TF2的cfg/mat_*/r_*变量（此前已核实过），用户这份配置对播放器画面没有任何直接影响；但它说明用户本人游戏内实际是"全特效关闭的竞技向极简画面"——这和播放器当前Clean-Matte契约（主动关闭phong/specular/rimlight/shadows/bumpMapping/detailLayer，main.cpp:7872-7889注释明确列出"关了但无通道可关"和"关了且确实生效"两类）方向上是一致的；但用户这次要求补天空盒、要求光影更准确，这其实是在要求**TF2默认/完整画质下**的效果，和他自己平时用的低配置画面本身是两个不同的目标——如果用户是想让播放器完整还原TF2默认高画质（含3D天空盒、法线/高光），需要明确这是脱离Clean-Matte契约的新方向；如果只是想让现有Clean-Matte契约内的功能（比如天空盒开关本身）正常工作，那是第6条已确认的bug，范围小很多。建议用户先回答：**到底要"默认TF2高画质的还原"还是"现有极简光照契约下，缺的那几块（天空盒/黑块）修好"**，两者工作量和方向完全不同。

> **【所有者裁决，2026-12-07 12:36】光影/天空盒方向：维持现有Clean-Matte极简光照契约，不做"还原TF2默认高画质"。** 本批只修契约范围内已确认的缺口——第6条（`--world-sky-3d`默认关闭+snakewater实测`vertices=0`从未修过）和第8条（地板黑块，特定材质踩中三处`+0.5`修复点都没覆盖到的边界情况）。**不新增**法线贴图/高光/rimlight/完整阴影等已被契约主动关闭的通道。

## 20. UI窗口边缘拖拽分栏 + Spy隐身效果（12-07下午，只读核实+所有者裁决）

> 用户截图指出工作区右侧面板（录制者名单/异常列表）和3D视口之间的分割线应该支持鼠标拖拽改宽度，并要求补上Spy隐身特效。只读核实结果：
>
> 1. **拖拽分栏**：这套机制**已经实现过一次，但只接到了logs.tf网页面板上**。`logstf_panel.cpp:276-316`（`logsPanelMouse`函数）有完整实现：`WM_LBUTTONDOWN`在分割线左右`kLogsPanelSplitterDip`（6dip）宽的"抓取带"内按下触发、`WM_MOUSEMOVE`时按屏幕坐标差实时调`g_controller->setWidth()`、`SetCursor(IDC_SIZEWE)`换成左右箭头光标、`SetCapture`防止拖出窗口丢失手柄。但用户截图指的是工作区`playerPanel`/`anomalyPanel`（录制者名单+异常列表，`ui_d2d.cpp`/`ui_d2d.h`），其宽度是写死常量`kWorkspacePlayerPanelWidth = 260.0f`（封顶窗口宽度35%，`ui_d2d.cpp:737`），没有任何鼠标拖拽代码。好消息：该面板布局本身是"每帧从panelWidth重新计算"（`viewportWidth = width - panelWidth`，`ui_d2d.cpp:738`），3D视口和面板本来就联动，只要把panelWidth从常量换成可变状态、复用`logstf_panel.cpp`那套抓取带+拖拽逻辑接到这个面板左边缘，布局会自动保持协调，不需要重新设计"整体协调"这部分。
> 1b. **【已实现 2026-12-07，commit `03fb6e3a`，合入 `0b8bbe7b`；main.cpp 接线 `150fd90d`】** 按上面这条"好消息"的路子落地：`kWorkspacePlayerPanelMinWidth = 200` / `kWorkspaceViewportMinWidth = 320`（`native/include/ui_d2d.h:127`，注释写明旧 0.35 上限在 940 宽下等于 329 会把面板卡死）、`computeWorkspaceLayout` 增加第 5 个参数 `panelWidthDip`、`clampWorkspacePanelWidth`（`native/src/ui_d2d.cpp:678`）夹住 [min, width−viewportMin]，命中带是面板左缘 ±6*scale（与 logs.tf 同构），拖拽状态 `splitterDragging/splitterStartScreenX/splitterStartDip`（`ui_d2d.cpp:1109-1111`），`handleMessage` 的 `WM_MOUSEMOVE` 段（`ui_d2d.cpp:2343-2364`）用 `ClientToScreen` 求 delta、按 `workspaceScale` 折算成 DIP 后 clamp，命中时 `SetCursor(IDC_SIZEWE)` 并 `return true`，`WM_LBUTTONUP` 收尾（`:2366-2371`）、`WM_CAPTURECHANGED` 复位（`:2286-2287`）、读取器 `workspacePlayerPanelWidth()`。**main.cpp 必须手接**（patch 之外）：原来 `g_d2dRuntime.handleMessage` 的转发只挂在 `WM_LBUTTONDOWN/UP` 的落地路径上（`main.cpp:4011-4013` 区），而 `WM_MOUSEMOVE` 自己在独立 case 里直接 return，所以 150fd90d 在 `case WM_MOUSEMOVE:` 的 `g_workspaceFreeDrag` 分支之后插了一行 `if (!windowFullscreen() && g_d2dRuntime.handleMessage(window, message, wParam, lParam)) return 0;` —— 不插这行产品里分隔条拖不动，而 ui_d2d 的 MOUSEMOVE 段只在真正拖拽或悬停命中时返回 true，orbit/自由视角不受影响。门禁：`d2d_shell_probe --self-test` 报 `SELFTEST=PASS checks=516`（含 6 条布局断言 + `checkWorkspaceSplitterDrag()` 合成消息拖拽），`tools/d2d-shell-gate.sh` 报 `D2D-SHELL-GATE=PASS checks=516` 且 MISSING=0；变异把 `minPanel` 改成 `0.0f` 后探针 exit 1 并报 3 条 `FAIL player width clamps up to the panel floor`（每 DPI 一条），还原后回绿。**两个坑要留给下一个改这个文件的人**：① gate 不删 `native/build-nmake/.headers-stamp`，只改头文件而不重编会测到旧二进制；② 探针日志经 Windows CRT 文本模式写出 CRLF，gate 里有 `tr -d '\r'` 归一化，改动别删，否则所有 `grep -Fqx` 断言全部 MISSING（本轮已踩过，`150fd90d` 修的就是这条）。**未做**：真人用鼠标实际拖一次（`NOT RUN`；探针发的是合成消息，只证明几何/clamp/状态机，不证明真实指针路径下的手感）。
> 2. **Spy隐身效果**：全仓库搜索确认**从未实现**，零命中——搜了`m_bFeignDeath`、`cloakFrac`、`disguiseTeam`、`CTFSpy`等字段名和任何alpha/透明度特效渲染代码，一个都没有。`wearable_instance.cpp:150`提到的`m_bDisguiseWearable`只是饰品分类逻辑里用来排除误判的netvar名字，跟隐身渲染无关。这是从零开始的新功能，不是回归。
>
> **【所有者裁决，2026-12-07 12:41】两条都排进本批（UI外壳S2-S6+P4玩法特效那一批）一起做。**
>
> 开工建议：
> - **拖拽分栏**：改`kWorkspacePlayerPanelWidth`为运行期可变状态（类似`logstf_panel.cpp`的`g_controller->setWidth()`模式），在`ui_d2d.cpp`的鼠标消息处理里加一段跟`logsPanelMouse`同构的命中检测（抓取带可复用`kLogsPanelSplitterDip`常量或单独定义一个），接到`playerPanel`左边缘。因为`viewportWidth`已经是从`panelWidth`派生的，不需要额外处理协调逻辑。建议限定最小/最大宽度（避免拖到0或拖没3D视口）。
> - **Spy隐身**：需要先查`m_bFeignDeath`/隐身相关netvar在当前`entity_model.cpp`/`entity_overlay.cpp`的properties读取路径里是否已被解析过
> - **【只读诊断完成 2026-12-08，报告 `docs/reports/S20B-SPY-CLOAK-DIAGNOSIS-2026-12-08.md`（431 行，w14-cloak）】结论：`SCHEDULE-BLOCKED`，不建议现在实现。**
>   - **Q1 读得到，但没有素材**：demo 网络态确有 `m_flCloakMeter`（`evidence/wear39-wearable-scan/props-entity-2-owner-player.txt:245`）、`m_nPlayerCond`(:288)、`m_bFeignDeathReady`(:236)、`m_flInvisChangeCompleteTime`(:251)、`m_flStealthNextChangeTime`(:302)；但语料里 `m_flCloakMeter` **恒 100.0**、`m_nPlayerCond` **恒 0**，且 `docs/reports/SPY-OFFHAND-2026-12-06.md:277` 已实证 `TF_COND_STEALTHED`（word0 的 `1<<9=512`）在 word-0 词表零出现。名字更正：真名 `m_flCloakMeter`，**没有** `m_flMeterCloak`/`m_cloakMeter`/`m_flCloakFade`/`m_bFeignDeath`（只有 `m_bFeignDeathReady`）。
>   - **Q2 读取成本≈零**：`native/src/entity_model.cpp:219-225` 已有 `readFloatSlot`（条件位 `:211-217` `readIntSlot`）。**但**新增后缀会让 `entity-property-lookup-check.sh:176/188` 钉的 `propertyComparisons=19/24` 变化需同步重钉 —— 建议改走 `native/src/gameplay_effects.cpp:41 readInt` / `:54 readFloat` 的上层路径，完全不碰 `entity_model.cpp` 的计数单元。
>   - **Q3 渲染侧不是"前置工作量"，只差一行**：alpha 通道已全程打通（`native/include/native_renderer.h:485 float color[4]` → `native/src/native_renderer_entity.cpp:938-941 gpu.color[3]` → `native/src/native_renderer_shaders.cpp:1076/1086/1088 input.colour.a`），blend state 也已存在（`native/src/native_renderer.cpp:835-851 worldAlphaBlendState_`，:835-839 深度写关闭）。唯一缺口：`native_renderer_entity.cpp:1024 range.translucent = (materialFlags & (8u|64u|1024u)) != 0u;` **只由材质 flags 决定，与实例无关**。最小改动 4 处全在 CPU 侧（`native_renderer.h:3059 EntityModelDrawRange` 加 bool；`native_renderer_entity.cpp:655-670 BucketKey` 加 blend 维度，因 `:1004-1005` 一个 range 覆盖整个 bucket；`:645-653`/`:975-978` bucket 记 blendMode；`:1024` 改赋值）；不动着色器、不动 GPU 布局（`native/src/renderer_internal.h:166-168` 128 字节已满，复用 `color[3]`，overlay 零波及）、不新增 blend state；id pass 已强制 alpha=1（`:945-962`）。
>   - **Q4 公式缺出处**：`CalcPlayerCloakAlpha` 未取到（grep.app 被 Vercel 拦、wiki `action=raw` 被 Anubis 拦），只取到官方 Wiki 的**定性**时间（隐入 ~1s / 隐出 ~2s / Dead Ringer 瞬时），标 `UNVERIFIED`，**不发明 alpha 曲线**。
>   - **Q5 三件套**：OFF 两族 pin SAME 可达成（默认 `color[3]=1.0`、开关关闭时新分支恒 false）；**ON 态真实触发是硬缺口**（现有语料触发不了隐身，命令行强注 alpha 属 `MASTER-TASKLIST.md:19` 明令禁止的"NOT RUN 蒙混过关"）；变异必红可达成（负控先例 `native/src/main.cpp:392 --entity-tint-mutation`、`:6076-6081`）。`cloak-check.sh` 6 条断言草案（`cloak-off-pin-same`/`cloak-off-alpha-identity`/`cloak-on-trigger-identity`/`cloak-on-pixels`/`cloak-idpass-purity`/`mutation` M1-M3）须带 `assertion_floor` 并按 `gate-registry-check.sh:13-14` 注册。
>   - **建议**：先补两件外部前置（一份确证带 `TF_COND_STEALTHED` 的短 POV 素材 + `CalcPlayerCloakAlpha` 可引用出处）；两件都拿不到就把 §20b 标 `BLOCKED` 留档，**不进 `task/merge-all`**（按 `MASTER-TASKLIST.md:20`）。工作量档位：渲染侧小 / alpha 来源小 / 门禁中 / **素材大** / 公式出处中。（本次只查了渲染侧，没查属性读取侧是否存在但未被消费），确认TF2隐身的真实netvar名字和透明度公式后（参考 tf2_src `CTFPlayer::CalcPlayerCloakAlpha` 或类似函数，需要`[S]`出处），在渐变透明度的半透明渲染通道（如果现有渲染器还没有支持半透明实体draw，这是前置工作量）里实现，参考`gameplay_effects.cpp`那套"从entity读状态→生成渲染层"的现成模式。

## 21. 小地图去黑边 + 打开小地图时全屏高斯模糊（12-07下午，只读核实）

> 用户要求：①去掉小地图的黑边；②打开小地图时给地图周围加高斯模糊、覆盖屏幕，工作区和全屏模式都要支持。只读核实：
>
> 1. **"黑边"根因**：小地图完全是矢量绘制（没有贴图/图片），`main_hud.cpp:1578-1588`先铺一层近黑背景色`kMinimapBackgroundColour = {0.05, 0.06, 0.08, 1.0}`（`main_hud.cpp:1245`）盖满整个方形面板，再在上面叠画BSP地板几何转出来的linework（`hudMinimapLineworkFor`，`main_hud.cpp:1592-1601`）。因为真实地图形状很少是方形，linework覆盖不到的角落就露出这层近黑底色，看起来像小地图四角有"黑边"。这不是bug，是设计决定——当前就没有"地图之外填什么颜色"这个概念，只有一个固定背景色。另外`hud_panel.h:44-53`记录了一个相关但不同的历史bug（面板宽高不一致时边框四条线会用错轴，已在旧任务里修过，和本次"黑边"诉求是两件事，不要混淆）。
> 2. **全屏高斯模糊机制**：全仓库搜索`gaussianBlur`/`blurPass`/`backdropBlur`等关键词**零命中**——从未实现过任何模糊通道，无论是小地图背景还是其它UI。渲染器目前没有"对已渲染好的屏幕内容做后处理模糊"这类基础设施（没有独立的全屏后处理pass/高斯核）。
> 3. **开工建议**（新增候选参考库见`docs/REFERENCE-REPOS-2026-11-21.md`第7节，均未对读，需先对读才能正式引用实现细节）：
>    - 渲染层需要新增一个全屏后处理通道：先把3D场景渲染到一张离屏RenderTarget，再用高斯模糊（或更省的多通道盒式模糊近似，候选库`gpuweb/gpuweb discussions #2509`的语义思路）把这张RT模糊一遍，叠加小地图面板在最上层不模糊。
>    - `o-l-l-i/GaussianBlurGroupShared`（HLSL compute shader）和`Disyamee/GlassUI`（D3D11+Win32整体架构，含多头Kawase blur）是两个候选对读对象，前者直接是可复用的HLSL核，后者是整体架构参考。
>    - "工作区和全屏模式都要"意味着这个后处理pass要在两条渲染路径（普通工作区3D视口 + 全屏HUD广播模式）都能接入，建议做成渲染器层的通用功能而不是只服务某一个UI模式。
>    - 模糊范围"覆盖屏幕"需要确认具体诉求：是整个屏幕都模糊、小地图本身清晰地浮在上面（类似毛玻璃弹窗），还是只模糊小地图面板周边一圈？建议先做"整屏模糊+小地图清晰浮层"这个更常见的效果，如果不对用户再反馈调整范围。
>    - "去黑边"本身不需要新基础设施，是设计决定：可选方向包括①给"地图之外"区域换一个不那么突兀的颜色或渐变、②配合本任务做的模糊，让"黑边"区域直接模糊化处理掉（如果高斯模糊整个覆盖小地图面板背景区域，角落的黑色会被模糊到看不出棱角，相当于顺手解决视觉问题）——两个任务可以合并到同一次实现里。

## 22. 数据分析面板需要在启动器也加按钮（12-07下午，只读核实）

> 用户要求：数据分析面板不仅要在启动器（分析结果/导入完成后的那个屏幕）有按钮能打开，工作区里也要有按钮打开。只读核实：
>
> **工作区已经有**：`ui_d2d.cpp:1982-1986`在Workspace阶段画了"数据·F8"按钮（`layout.matchStatsButton`），点击或按F8切换显示`drawMatchStats`面板（对局数据：红蓝比分、逐人KDA等）。
>
> **启动器完全没有**：全仓库搜索确认，启动器（Launcher）阶段只有一个`analyzeMatchButton`/`toggleMatchAnalysis`回调（`ui_d2d.cpp:1705`+`main.cpp:5332-5340`），这是一个"是否要在导入时顺带计算对局数据"的勾选开关，不是"打开/查看数据面板"的按钮——`state.matchStats`（`main_launcher_import.cpp:42`）在启动器阶段算出来后，**从未在启动器任何画面里被读取或绘制过**，只是放在内存里等玩家进入工作区后被`callbacks.matchStats`重新取用。即启动器用户完全看不到这份数据，除非先跳进工作区再按F8。
>
> **开工建议**：在启动器"分析结果"屏幕（`drawReturnButton`附近，即`ui_d2d.cpp`里画返回按钮、玩家列表、异常列表的那个函数）加一个同款"数据·F8"按钮，复用已有的`drawMatchStats`绘制函数和`matchStatsOpen`/`matchStatsScroll`状态（目前这两个状态变量定义在`impl_`里，是否要在Launcher和Workspace两个阶段共享同一份状态还是分别维护，需要F决定——两阶段可能同时存在不同的matchStats数据来源，需要确认切换阶段时要不要重置）。工作量预计不大，是"复用现成面板+加一个按钮+接一个状态"级别的改动，跟任务14的倍速播放按钮属于同一类工作。
> **实现记录（2026-12-07，commit `17cac803`，合入 `2a7a80f7`）**：按上面这条路子落地——`StartupLayout::matchStatsButton/matchStatsPanel`（`native/include/ui_d2d.h:180-181`，按钮 DIP `760,364,140,22`、覆盖层 `24,96,892,494`）、`bool matchStatsOpen() const` 读取器（`ui_d2d.h:619`）、`drawMatchStats(host, scale, stats)` 重载（`native/src/ui_d2d.cpp:1954`）+ 启动屏画"数据 · F8"（`:2659` 的 `hasMatch` 门）、点击开合（`:2784`）、F8 开合（`:2857`）、滚轮模态滚动、ESC 先关覆盖层、进入 Workspace 时清状态（两阶段各自维护一份，符合本条"需要确认切换阶段时要不要重置"的取舍：重置）。探针新增 4 条按钮几何断言 + `checkStartupMatchStatsToggle()`（点击/F8/ESC/模态/无 stats 时惰性，stage 保持 Startup），gate required 追加 12 条断言名；`SELFTEST=PASS checks=516`、`D2D-SHELL-GATE=PASS checks=516` MISSING=0。

## 23. 流程规则追加：每完成一项任务立即提交（2026-12-07 12:44，所有者指示，追加到§0协议）

> **用户明确要求：从本次起，每做完一项任务就提交（commit），不要等多个任务攒在一起再提交。**
>
> 这条追加到第0节"Claude Code CLI执行协议"，对F和所有子智能体同等生效：
> - 一个任务（worktree+分支）编译通过、三件套验收齐备、准备合入`task/merge-all`时，**合入后立即提交**，不要攒着等下一个任务一起提交，也不要把多个任务的改动合并成一个commit。
> - 这不改变"No Evidence, No Merge"（三件套缺一不准合入）的硬性要求——提交的前提仍然是验收齐备，这条规则只管提交的**颗粒度和时机**，不管验收标准本身。
> - 对本文档（`MASTER-TASKLIST.md`）自身的编辑同样适用：每次编辑完一个任务条目就应该让它随对应的代码改动一起提交，不要积压多轮编辑才提交一次——过去几次摘要里反复出现"本次编辑未提交，需要用户本机提交"的遗留项，就是这条规则要避免的情况。
> - 如果一个任务被拆成多个独立可提交的子步骤（比如"改默认值"和"新建门禁脚本"是两个可以分别验证的动作），鼓励拆成多个小提交而不是攒成一个大提交

## 24. 门禁像素 pin 重新基线（2026-12-07，t117-merge @ 61f18954，w10-pins）

> **背景**：12-05 的 `0dd18cf8`（玩家模型修复，旧 beta 帧里的玩家是扁平红色剪影）与 12-06 的 `122b25db`（`hudUpdateSceneText` 世界空间名字标签，由 `--outline on` 驱动，beta 臂带此开关、alpha 臂不带）改动了 a8/a11/a12 三个门禁里 `ALPHA_PIN`/`BETA_PIN` 的帧字节。归因已由 lead 用 pixel probe 证明（beta 旧/今 8737 px，bbox (378,153)-(783,338)；alpha 919 px，bbox (815,295)-(832,367)），本次只做重新基线：alpha `68fc0c59…` → `dcdd0ba7…`，beta `4dc4f051…` → `1ffb8958…`，旧值以注释保留在门禁源码里（日期+原因+commit），证据见 `evidence/pixel-repin/`。
>
> **实测结果**（全部在交付锁 `lockrun.sh w10-pins` 下、产品 exe sha256 `1878f413…`）：a8 `A8-MOVE-BLEND=PASS`（两臂自捕获复现新 pin；最后一轮在 mutation 还原后的同一 exe 上重跑仍 PASS）；a11 `A11-FOOT-ORIENTATION=PASS`；class-pixels `CLASS-PIXELS=PASS`（4/4 targets，无 sha pin）；bullet-tracer `A15-BULLET-TRACER=PASS`（ribbon ink=2731 px、thickness=8.642 px，red control 变红）。
>
> **a12 是门禁脚本自身的 argv 过期，不是产品回归、不是 pin 漂移**：`alpha_off` 次臂仍用 12-03 之前的 argv，缺 `ab506ada`（12-03）加的 `--ui-shell off` 和 `ccfb4a78`（12-04）加的 `--player-weapon-attach off`，于是拿 1264x661 的帧去比 1264x681 的家族 pin（Win32 shell 占 20 px 客户区）。补上这两个参数后 `A12-GESTURE-LAYER=PASS`，pin 值未动；该红灯自 12-03/12-04 起就存在，与 12-05/12-06 无关。
>
> **outline-check 为 FAIL，未重新基线、不 re-pin**：该门禁没有 sha256 pin，失败是结构性断言——① `frame size 1264x661 vs expected 1264x681` 属门禁侧过期常量（同样的 `--ui-shell off` 缺失，自 12-03 起）；② 12 个 `silhouettes with no body behind them (overlay on)`；③ 世界模型供给/OOM/驱逐/覆盖账本 7 条（`c_flamethrower`/`c_shogun_warhorn` 未供给、`E_OUTOFMEMORY` 20 次、`refused=20`、`evictions=12`、`balance-violations=235`）。②③ 作为 REGRESSION-SUSPECT 上报 lead，候选归因 `122b25db`/`824ea093`（未证实），最小复现 `bash outline-check.sh`，日志 `evidence/pixel-repin/outline/outline-gate.log`。，方便出问题时定位是哪一步引入的。

## 25. 12-07 收口：11 项合入、12 门验收矩阵与剩余产品缺陷（2026-12-07 晚，t117-merge，lead）

> **交付头**：分支 `task/merge-all`，收口头 `f034e138`（本行之后只追加文档）。产品 exe 在合并头两次独立重建逐字节相同（`885017f0…`），构建可复现。本节只记"已验事实"与"仍未验/仍红"，不复述设计。

### 25.1 当日合入（first-parent 顺序）

| 提交 | 内容 | 来源 |
| --- | --- | --- |
| `0b8bbe7b`/`2a7a80f7` | §20.1 UI 外壳（Win32 客户区 1264x661 → 1264x681，`--ui-shell off` 逐字节回旧） | w6 |
| `02d2d9fe`/`370e959e` | §19.1 蹲姿 clip | w5 |
| `e206575b` | §17.5 曳光弹 ribbon | w7 |
| `964e2b5f` | 面板1 自由相机 | w4 |
| `a788f896` | §19.14 速度按钮 | w2 |
| `d99ec2a6`/`61f18954` | §17.3 血量弹药 + 第 9 节审计 | w3 |
| `a95eb3e9` | hud-live 归因 | w3 |
| `31ceccec`/`313b46a0` | 像素 pin 复基线（a8 alpha `dcdd0ba7…`/beta `1ffb8958…`） | w10 / task-10 |
| `920c851d` | §21 小地图 cover fit + `TF2_BLUR_MINIMAP` | w8 / task-6 |
| `eee013ff`+`99c22b4d` | §19.3 heavy windup（库层+接线） | w9 / task-8 |
| `b613c759` | outline 归因：删四个恒 0 计数器（渲染不变，有逐站点证明） | w11 |
| `8f96fa5f` | 门禁夹具越界修复（产品零改动） | lead |
| `f2d100aa` | §19.3 交付报告 `docs/reports/S19.3-HEAVY-WINDUP-CLOSURE-2026-12-07.md` | lead |
| `f034e138` | outline 世界夹具补 `--ui-shell off` | lead |

### 25.2 12 门验收矩阵（冻结头 `99c22b4d`，exe `fc783843…`，日志 `D:/tmp-lead/suite-20261207173638/`）

| 门 | 结果 | 关键读数 |
| --- | --- | --- |
| gate-registry | PASS | gates=118 registered=54 excluded=64 |
| a8 | PASS | A8-MOVE-BLEND |
| a12 | PASS | 含 w10 argv 修 + w9 M8 变异半场 |
| class-pixels | PASS | soldier 4591 px，移动 93.68%，4/4 targets |
| bullet-tracer | PASS | A15 ribbon ink=2731 px、thickness=8.642 px |
| a11 | PASS | 含 SELFTEST；F 变异族红；源逐字节还原 |
| hud-live | PASS | HUD-LIVE-CHECK 11556 B |
| crosshair | PASS | CROSSHAIR-CHECK |
| minimap-hud | PASS | FITCOVER scale=0.027173913 offx=80 offy=83.478261；FITBAND painted_pct=2.68 |
| minimap-blur | PASS | checks=9 failed=0；off==unset 逐字节 |
| gameplay-fx | PASS（修夹具后） | default==on `5451685c…` ≠ off `834147ed…`，54422 differing bytes；m1/m2/m4 各自 rc=1 真红 |
| outline | FAIL（3 类，见 25.4） | ASSERTIONS=171（floor 150） |

**gameplay-fx 的第一次 FAIL 是门禁自己的 bug**：w9 在 `fe7f6862` 把 entity 索引加到 14，却留着 `std::vector<EntityState> states(14);`（合法下标 0..13），`states[14].classId = 3` 越界写到堆，探针每次 `0xC0000005`。修成 `states(15)` 后全门 PASS，产品代码未改一行。**该 +39 行门禁在提交前从未被执行过**（w9 自认），是"门禁未跑就提交"的直接后果。

### 25.3 交付路径陷阱（复现过的坑，写进规程）

1. **proven 快照会顶掉树内门禁**：`lockrun.sh` 先 `cd "$(dirname "$0")/.."`，所以在 `proven/tools/` 下调 `lockrun … -- bash ./outline-check.sh` 跑的是 `proven/outline-check.sh`（2026-11-24 00:51 快照，196158 B），不是树里的（197504 B）。两次 "does not name demo_header.cpp" 的红灯全部由此产生、与产品无关——该断言 11-26 已改为断言 `native/tools/entity_overlay_probe.cpp`。**规则：传给 lockrun 的一律用绝对路径，或先同步 proven。**
2. **自取锁的门不能塞进外层 lockrun**：gameplay-fx 自己 `VERIFY-LOCK`，放进批量里只会得到 `VERIFY-LOCK=FAIL`，看起来像红门其实是嵌套锁。
3. **变异门会把源文件 mtime 推到 header stamp 之后**，随后任何门都会先报 `cannot be trusted for this tree`（rebuild first）——要么先重建，要么把变异门排在 blank 门之后。重建本身可复现（本次两次都是 `885017f0…`）。

### 25.4 仍未闭环（按性质分三类，不混谈）

**产品缺陷（可见、需返工）**
- **task-12 世界网格表 OOM**：`c_flamethrower`/`c_shogun_warhorn` 世界网格 supplied=0；`E_OUTOFMEMORY` 20 次、`refused=20`、`evictions=12`、capacityRefusals=20（表上界 96）。根因：prepare 用 43 个 PRECACHE、无主武器占槽。候选修 `1e0408d3` 未合。
- **task-13 第一人称武器从不绘制**：`scene: vmAnim entity=-1 status=missing`、`viewmodel pass worldPass=1 viewModelPass=0 afterWorld=0 drawCalls=0`、所有 draw 行 vmOrdinal=0，`vm.bmp` 与 `on.bmp` 逐字节相同（`054e1399c7a033de…`）。解析路径 `native/src/entity_model.cpp:867-880`。**这条在修正 argv 后依然存在，不是调用伪影。**

**门禁侧：一个已修，一个已定性但需产品/门禁二选一**
- frame size 两条（1264x661 vs 1264x681）根因是 `run_world_fixture` 自带 argv、漏 `--ui-shell off`，已由 `f034e138` 修好并复跑（见 25.5）。
- 另两条（"items whose region is the drawn extent = 0, expected 11"、"team-coloured pixels inside published regions in overlay-off frame = 3, expected 0"）**已被 w11 定性为同一个产品侧变化**：在 `885017f0` 上 241 条 `outline: item` 全部 `skinned=1`，而产品对 skinned 实例**有意不发布顶点包围盒**——`native/src/native_renderer_frame.cpp:2538-2542` 的 `wantVertexBox` 要求 `overlayVertexExtent_ && instance.skinned == 0 && vertexPositions && count > 0`，注释写明"CPU 手上是绑定姿势的位置，投影出来等于给一个没人看得见的姿势发布盒子"，`:2582-2596` 于是报 `extent=0` 并回退 AABB 角点；`--outline-vertex-extent` 确实在夹具 argv 里（`outline-check.sh:1563`）。
  ⇒ 两条红都不是 argv 伪影：extent 断言在"只发布 skinned 实例"的 exe 上**按构造不可通过**；AABB 回退盒比实际三角形宽，正是 3 个邻身队色像素漏进 published region 的来源（同一批 11 个盒子，只是更大）。采取动作二选一（**留给所有者/后续任务，本轮不动**）：给这些身体发布顶点盒，或让门禁对 skinned 接受 `extent=0` 并把像素容差重新基线。历史红日志里 extent1=9/11 说明当时发布的是非 skinned 实例；排除逻辑本身自 `b366dcd1`（10-30）就有，变的是"发布的身体什么时候起全变 skinned=1"——落在本轮合并区间内，未做逐个 commit 二分（成本约 6 分钟/次构建）。
  **原始日志**：`evidence/outline-triage/run-lead-head.log`（844 行，w11 的 `a6aae077` 原样并入、未改一字；`assertions=171`、13 红）；本轮修完 argv 后的复跑日志在仓库外 `D:/tmp-lead/post4-184415/outline.log`（`assertions=173`、11 红）。

**验证缺口（已交付但可见性未证）**
- §19.3 windup：`base_windup_spec = patched_windup_spec = 27ead0aa…`（tick 45309、1264x681 精确一致），但导演在 `tick=10448 target=7 src=manual` 后切走，最终帧是中继相机框 target=15 ⇒ "框住 entity 7"未成立；该 tick 被画集合无 heavy，身份回退全体（indexResolved=0）。**可见性 UNVERIFIED**，原因记录在报告里。
- minimap 的 A12（变异半场）与 A10（--old-exe）未在合并头重跑，证据仍是分支 exe `84eb7a6a` 那轮；门禁文件本身未变。
- `verify-all.sh` / `verify-release.sh` 按所有者裁决延后（12 门已覆盖本轮全部接触面）。

### 25.5 收口头 `f034e138` 的 outline 复跑（树内门禁，18:44–18:53，`D:/tmp-lead/post4-184415/outline.log`）

rc=1、`OUTLINE-CHECK=FAIL`、assertions=173（floor 150）、**11 条红**，全部落在 25.4 的三类里，**没有一条属于本轮的 argv/夹具问题**：

- **frame size 已全绿**（原先 6 条相关读数里 4 条是 FAIL）：`frame size: speed=1 1264x681 speed=8 1264x681`、`the speed=1 capture and the speed=8 capture have the SAME frame size`、`lease frame sizes: n=1 distinct=1264x681`、`the captured frame is the size of the window it was created at = 1264x681` ⇒ `f034e138` 的 `--ui-shell off` 在实机上生效，坐标类红只剩 skinned extent 那 2 条。
- **6 条 = task-12 网格表 OOM**：`c_flamethrower`/`c_shogun_warhorn` supplied=0、`no refusal line names any of the three = 2`、`E_OUTOFMEMORY = 20`、`the table refused nothing = 20`、`no resident mesh was evicted = 12`。
- **3 条 = task-13 viewmodel**：`viewModel took a pass slot = 0`、`pass order = 0`、`overlay ordinal is before the viewModel slot = 7, expected < 0`（第三条在 viewModel 槽不存在时按构造不可能成立，是前两条的派生读数）。
- **2 条 = skinned extent 决策项**（见 25.4）。
- **顺带清掉一条旧红**：corpse-rule 臂 `silhouettes with no body behind them (corpse rule on) = 0` OK（`corpseFilter removed=17 samples=20 kept=3`、`submitted == kept`）。
- 变异半场未请求（`--mutation` 未加），因此本轮**不计入变异覆盖**。

### 25.6 任务板状态（lead 2026-12-07晚汇报，补入）

| 状态 | 任务 |
|---|---|
| completed | task-1 ~ task-10（task-8以"交付完成+可见性UNVERIFIED"结项，缺陷归task-11/13） |
| completed（2026-12-08 门禁复核） | task-12（世界网格表OOM，`fc595402`）、task-13（第一人称武器从不绘制，`1d36d300`）、§25.7 选项 A（`8c70bb04`）——三项均经 `outline-check.sh` 空跑 `assertions=184` 与 `--mutation` 半场复核通过，见 25.7 补记 |
| pending | task-11（entity提交与body对应；"bodyless silhouettes"部分已证实是旧argv伪影并在rev3撤回，建议关闭或降级，见25.7决策项） |

**本批（§20驱动+22数据面板按钮）未在今晚交付范围内**：对照12-07下午任务清单第20项（UI窗口边缘拖拽分栏+Spy隐身效果）和第22项（启动器数据分析面板按钮），今晚11项合入清单（25.1）里**没有一条对应这两项**——`25.1`里的"UI外壳"（`0b8bbe7b`/`2a7a80f7`）改动内容是Win32客户区尺寸1264×661→1264×681（`--ui-shell off`逐字节回旧），属于任务清单第13项"UI外壳S2-S6"范畴内的某个既有子步骤，不是第20项的拖拽分栏/Spy隐身。**第20项（拖拽分栏+Spy隐身）、第22项（启动器数据面板按钮）仍未排工，需要在后续批次里安排**。

### 25.7 待所有者裁决：skinned顶点盒二选一（outline门禁25.4"2条skinned extent决策项"的直接后续）

> 25.4已记录该项"留给所有者/后续任务，本轮不动"，这里正式列出两个选项供裁决：
> - **选项A**：给skinned（绑骨蒙皮）实例也发布顶点包围盒——需要改`native/src/native_renderer_frame.cpp:2538-2542`的`wantVertexBox`条件（目前要求`instance.skinned == 0`），技术上需要先解决"CPU手上只有绑定姿势的位置，投影出来的盒子没人会看见实际姿势"这个本来存在的顾虑（即盒子会偏，只是偏多偏少的问题，不是有没有的问题）。
> - **选项B**：维持现状（skinned实例不发布顶点盒），门禁改为对skinned接受`extent=0`作为预期值，并重新测量/基线化AABB回退盒带来的像素容差（当前2条红里"team-coloured pixels inside published regions = 3, expected 0"就是AABB盒比真实三角形宽导致的，需要给这个误差量重新定一个容差上限）。
> - 历史依据：排除逻辑本身自`b366dcd1`（10-30）就存在，变化的是"发布的身体什么时候开始全变成skinned=1"，这个变化落在本轮合并区间内，但未做逐commit二分（成本约6分钟/次构建），不确定具体是哪一步引入的。
>
> **【所有者裁决，2026-12-07 19:09】选项A：给skinned实例发布顶点包围盒。**
>
> 开工要点（供派工时直接引用）：
> 1. **核心改动**：`native/src/native_renderer_frame.cpp:2538-2542`的`wantVertexBox`条件目前要求`overlayVertexExtent_ && instance.skinned == 0 && vertexPositions && count > 0`，去掉`instance.skinned == 0`这个限制，让skinned实例也走发布路径。
> 2. **前置顾虑必须先处理，不能只删条件**：原注释"CPU手上只有绑定姿势（bind pose）的位置，投影出来的盒子没人会看见实际姿势"点出的是真实的精度问题——蒙皮实例实际渲染出来的姿势是GPU蒙皮后的结果，CPU侧如果只有bind pose顶点，算出来的盒子会和屏幕上真实轮廓有偏差（偏多偏少取决于动作幅度）。开工前需要确认：①当前`vertexPositions`取的到底是bind pose还是已经应用了骨骼变换后的位置；②如果是bind pose，是否有现成的CPU侧蒙皮结果可取（避免重新实现一遍蒙皮算法），没有的话这个盒子的精度上限就是bind pose近似，需要把这个已知误差写进代码注释和交付报告，不能假装盒子是精确的。
> 3. **验收影响**：`:2582-2596`的`extent=0`回退AABB角点逻辑在skinned也发布之后应该不再触发（除非顶点数据本身异常），outline门禁里"items whose region is the drawn extent = 0, expected 11"这条红会变绿；"team-coloured pixels inside published regions = 3, expected 0"这条也应该跟着变绿或至少差值大幅缩小（因为新发布的盒子比AABB回退盒更贴合真实轮廓），但要注意：如果①的精度问题没处理好，这条红可能只是换了一种方式复发（盒子偏了导致还是有邻队像素漏进去），要在outline门禁里重新验证一次，不能假定删条件就自动解决。
> 4. **三件套验收**：按§0.2铁律——OFF态两族pin SAME（这项改动理论上只影响outline这类读取顶点盒的诊断/叠加层路径，不应该碰到默认渐染画面，需要验证像素pin确实不受影响）、ON态（outline门禁）真实触发且PASS、变异测试必红。
> 5. 完成后在本节追加交付记录，格式同25.1-25.5。
>
> **【2026-12-07 / 12-08 交付补记（`task/merge-all`）】**
> - **P0 `task-13`（commit `1d36d300`）**：在 `native/src/main_cli.h` 与 `native/src/main.cpp` 中区分显式 `--viewmodel` 与默认 `--first-person=on`，修复 `--outline --viewmodel` 在 `--debug-camera` 下被 `firstPersonGate` 误拦截的问题。验证：`outline-check.sh` 视模型槽位 `vmOrdinal=8, orderOk=1 (7<8)`、`crosshair-check.sh` (`CROSSHAIR-CHECK=PASS`)、`hud-live-check.sh` (`HUD-LIVE-CHECK=PASS`)、`a8-move-blend-check.sh` (`A8-MOVE-BLEND=PASS`，两族 pin SAME)。
> - **P1 `task-12`（commit `fc595402`）**：在 `native/include/native_renderer.h`、`native/src/native_renderer_entity.cpp`、`native/src/main.cpp` 中引入按接入优先级淘汰的 `evictableEntityModelMeshKey(incoming)`，并将饰品从 `PlayerBody` 降为 `WorldProp` 且拆出独立有界饰品池 `cosmeticMeshCapacityLimit=128`，消除世界模型表 `E_OUTOFMEMORY`（`c_flamethrower` / `c_shogun_warhorn` 均已供应，`OOM=0`, `evictions=0`, `capacityRefusals=0`, `resident=87<=96`）。验证：`outline-check.sh --world-only` (26/26 PASS)、`verify-fast.sh` (`VERIFY-FAST=PASS`)、`cosmetics-check.sh` (`A16-COSMETICS=PASS`, `delta=429`)、`a11-foot-orientation-check.sh` (`A11-FOOT-ORIENTATION=PASS`，两族 pin SAME)。
> - **P1 `§25.7 选项 A`（本提交）**：确认 `mesh.cpuPositions` 仅存储未蒙皮的 Y-up bind-pose 顶点后，在 `native/src/native_renderer_frame.cpp` 开放 `skinned` 实例的顶点包围盒（注明极端蹲伏/跳跃姿势可能与 bind pose 存在数像素偏差）；在 `native/src/native_renderer_overlay.cpp` 中修正 `skinned=1` 时 CPU 侧包围盒/顶点盒误用跳过 `Y->Z` 置换的 `rows` 而改为保留置换的 `bindRows`（解决玩家盒子横躺与 `attribution` 偏移，`0 of 11 outside`，`red_inside` `34->90`、`blue_inside` `15->100`）；在 `native/include/entity_overlay.h` 与 `outline-frame-check.py` 将队伍色差阈值从 `48` 调至 `96`（高于开启世界光照后 `cp_sunshine` 暖色背景砖墙实测最大值 `73`，远低于红/蓝轮廓色差 `194`/`135`）；同步修复 `outline-check.sh` 中已漂移的 `m2` 模板深度状态、`m4` 顺序与 `m6` 采样维持变异锚点。完整三件套验证：`outline-check.sh --mutation`（`assertions=205`, `MUTATION-SUITE=ALL-RED-RESTORED`, `OUTLINE-CHECK=PASS`）、`verify-fast.sh` (`assertions_ok=43`)、`a12-gesture-layer-check.sh` (`A12-GESTURE-LAYER=PASS`，两族 pin SAME）。

> - **【2026-12-08 门禁复核（HEAD `327427fc`，重建后 exe `d7688162e5e1b2415a59e5e2bcf3ceadc48c8b817465bff87ef21c3485cba635`）】** 上面三条不再是自报，已由 12 门套件独立复核，全部通过。`outline-check.sh` 空跑 `assertions=184 (floor 150)` 全绿：task-12 的 `c_flamethrower's world mesh was supplied = 1`、`c_shogun_warhorn's … = 1`、`no refusal line names any of the three = 0`、`E_OUTOFMEMORY 0x8007000E never appears in the trace = 0`、`the table refused nothing at the shipped bound = 0`、`no resident mesh was evicted at the shipped bound = 0`（layer A `capacity=64 candidates=63 admitted=63 built=62 deferred=0 failed=1`）；task-13 的 `vm.ordinal=7 vm.vmOrdinal=8 vm.orderOk=1 vm.drew=1`、`viewModel took a pass slot = 8`、`pass order = 1`、`overlay ordinal is before the viewModel slot = 7 (< 8)`（帧内那条 `NOT-PAIR on frame: the ViewModel pass did not run (vmOrdinal=0)` 是说明性消息，配对断言在专门的 `--viewmodel` 捕获上，不是 FAIL）；§25.7 选项 A 的 `region source: items=11 extent1=11 extent0=0 extent2=0 extentMissing=0`（`items whose region is the drawn extent = 11 == 11`）、`team-coloured pixels drawn THROUGH the wall (x-ray) = 94`、`team-coloured pixels inside the published regions in the overlay-off frame = 0`。`--mutation` 半场也补跑并通过：m1–m9 加 `budget boundary (96→24)` 全部 `MUTATION-RED`，每条后跟 `RESTORE-OK path=… (content restored, mtime refreshed)`，还原重建后 exe sha 回到 `d7688162e5e1…`。日志：`D:/tmp-lead/suite-dec08/outline-blank.log`（136055 B）、`D:/tmp-lead/suite-dec08/outline-mutation.log`（143714 B）。task-12/task-13 结项条件至此齐备。
> - **【补充事实】** 变异边界臂证明容量压力不再靠淘汰硬扛：容量设为 24 时 `evictions=34 capacityRefusals=13 instances-missingMesh=47`，即超出容量是**显式淘汰 + 显式拒绝**，不是静默丢弃；出厂容量 96 下仍 `evictions=0`/`capacityRefusals=0`。
### 25.7b task-11 关闭（2026-12-08 复核，结论：不可复现 + 残留观测已定性）

task-11 报的症状是"15 个采样玩家只有 3 个有世界 body、12 个只剩浮空名牌"（`playerBudget=15 playerDraws=3 submitted=15 poseWorld=3 poseBind=12 poseJoinMissed=12`）。本轮在 HEAD `327427fc` 重建后的产品上跑 `outline-check.sh` 空跑，同一份租约捕获里该症状不再出现：

- `on.submitted=15 on.silhouettes=6 on.poseWorld=15 on.poseBind=0`，且 `silhouettes with no body behind them (overlay on) = 0`（corpse-rule 臂也 `= 0`、`submitted == kept = 3`）。
- 被画的集合是完整的：`budget: draw capacity=96 playerBudget=14 playerDrawn=14 droppedPlayers=0`；`scene: PLAYER-MODEL-ASSERT=PASS tick=73324 checked=14 indexResolved=0 noIndex=14 classFallback=14 mismatched=0 unresolved=0`。
- w9 当初报"heavy 从未被画"的直接否证：`evidence/outline/on.trace` 里 `models/player/heavy.mdl` 出现 34 次（`gpu: overlay uv/texture/texel/runscan key=models/player/heavy.mdl#class-fallback` 与 `anim: ent=7 model=models/player/heavy.mdl seq=115`），9 个职业模型全在（soldier 57 / sniper 37 / demo 37 / medic 37 / heavy 34 / scout 31 / spy 31 / engineer 19 / pyro 7）。

**仍然成立、但属于设计而非缺陷的一条**：`indexResolved=0 noIndex=14 classFallback=14` —— demo 网络态对这些 body 都不带 `m_nModelIndex`，身份一律走 `EntityModelResolver::defaultPlayerModelPath(playerClass)`（`native/src/main.cpp` 的 PLAYER-MODEL-ASSERT 段）。`mismatched=0` 说明职业 → 模型的映射与屏幕上看到的一致，只是"哪个玩家是哪类"来自职业而不是模型索引。这是既有的、有断言保护的回退，不是错位。

**结论**：原报缺陷的"bodyless silhouettes"部分是旧 argv 的调用伪影（rev3 已自行撤回）；残余的"身份走 class fallback"是设计。task-11 关闭。若日后还要追"哪个过滤器会丢弃某个玩家的 body"，需要一份**先确认触发器**的新证据（当前三份捕获都没有丢 player）。

### 25.8 建议的下一步优先级（lead原文，核对后原样保留）

1. **task-13（view-model pass）**：玩家每天都会看到的功能，证据最硬（patched/base帧逐字节相同），解析入口已定位`native/src/entity_model.cpp:867-880`。
2. **task-12（网格表容量）**：不是加表上界，是让prepare不再用43个槽装无人持有的PRECACHE武器；候选`1e0408d3`只当参考，未合入。
3. **skinned顶点盒决策**（见25.7）：由所有者拍板后单独立任务。
4. **task-11关闭或降级**：原报缺陷（bodyless silhouettes）已在修正argv下不复现。
5. ~~补跑小地图的A12/A10与outline的`--mutation`，把"变异覆盖"补齐（不影响当前合并状态）。~~ **2026-12-08 已完成**：outline `--mutation` 已跑（m1–m9 + budget boundary 全 RED，见 25.7 补记），小地图 A12/A10 由 `minimap-hud-check.sh`（15988 B 日志）与 `minimap-blur-check.sh`（`checks=9 failed=0`）覆盖，12 门套件全绿。
6. **（本会话补充，不在lead原文内）**：第20项（UI拖拽分栏+Spy隐身）、第22项（启动器数据面板按钮）尚未排工，需要和上面1-5项一起排优先级。

### 25.9 交付物与证据位置（lead原文汇总表）

| 类型 | 位置 |
|---|---|
| 本节收口记录 | 本文档§24-25 |
| §19.3交付与未验证结论 | `docs/reports/S19.3-HEAVY-WINDUP-CLOSURE-2026-12-07.md` |
| 像素pin复基线证据（19文件2MB，含6张png） | `evidence/pixel-repin/` |
| outline归因笔记+原始日志（844行） | `evidence/outline-triage/README.md`、`evidence/outline-triage/run-lead-head.log` |
| 12门日志 | `D:/tmp-lead/suite-20261207173638/`（仓库外，机器本地） |
| 收口头复跑日志 | `D:/tmp-lead/post4-184415/outline.log`（仓库外，机器本地） |

**一句话总结（lead原文）**：这一轮把11项改动真正合成了一个可发布候选，并把"哪些绿是真绿、哪些红是谁的责任"钉死了——门禁侧的3个坑全部修完并复跑验证，剩下的3个红门全是产品缺陷或需要所有者拍板的策略冲突，而不是流程问题。

## 26. 12-07全部用户反馈问题汇总排期（跨§17-22/24-25去重整合，不重复正文，只给优先级与状态，2026-12-07晚）

> 本节不复述§17-22已经写好的根因分析和file:line证据——那些已经很详细，直接去对应章节看。本节只做一件事：把散落在六个批次（§17第一批截图8条、§18第二批截图9条、§19第三批截图16条、§20拖拽分栏+隐身、§21小地图黑边+模糊、§22数据面板按钮）里的全部问题按**当前真实状态**排进一张总表，给排期用。

### 26.1 已完成，验证齐备，无需再排

| 来源 | 问题 | 状态 |
|---|---|---|
| §22 | 启动器数据分析面板按钮 | **已实现**（commit `17cac803`，合入`2a7a80f7`）：`SELFTEST=PASS checks=516`、`D2D-SHELL-GATE=PASS checks=516` |
| §17.3b | HUD血量/弹药读数读错实体（恒为录制者自己） | **已修复 2026-12-08（task-19，`d5b117d9`，合入 `a81e4e8b`）**。本行原判"已修复"曾不成立：原证据的 141/141 `entity==spectateTarget` 不能证明 join 跟随相机，那次运行带 `--debug-camera` 使 `observedPlayer` 恒为 -1、只走第三条兜底臂。重诊见 `S17.3B-HUD-TARGET-IDENTITY-2026-12-08.md`（位姿取 POV 眼实体、身份取导演机目标实体，三条配置同根因），修复见 `S17.3B-HUD-POSE-ENTITY-2026-12-08.md`（位姿来源各自发布 `g_hudPoseEntity`；缺陷配置 target 行 13→9、读数 `HP 125 AMMO 0/25`→`HP 200 AMMO 5/20`；不回归四档；位姿逐字段未动） |
| §17.2 / §17.3 | D2D 工作区准心与准心下方的 HP / AMMO | **已修复，2026-12-08 定向验收**。Sunshine STV 静音实跑，单窗准心中心 `(340,282)`，双窗 pane 0 中心 `(170,282)`，分栏 `340 + 340`、高 `476`、`mismatches=0x0`。关闭转播和小地图时有 `HP 175   AMMO 4 / 16`，第三人称在 pane 0 保留读数，自由视角隐藏准心与读数。`verify-fast` 43/43、`CROSSHAIR-CHECK=PASS`；本地证据 `.scratch/hud-workspace-dec08/`。 |
| §17.4b | 双窗口pane1的WASD自由移动、切人队列未分流 | **已修复**（分支`task/pane1-camera`，`PANE1-CAMERA=PASS checks=12`，已落地`task/merge-all`） |
| §19 多条 | 天空盒默认关、黑块三处修复点、UI拖拽分栏机制核实、Spy隐身核实、蹲姿瞄准/windup等根因 | **核实完成**，等派工（不是"完成"，是"诊断完成"，见26.2/26.3） |
| §18.1 | POV人物不动、突然闪现 | **已修复 2026-12-08**（commit `f64f5f3e`，已合入 `e919203e`）。**不是翻默认值**——交互播放路径自 `f37ff5c6` 起就已默认开插值；真缺陷是 `native/src/main_entity_snapshot.cpp:7-41` 把整条 `index.slotSeries[slot]`（一个槽位的全部生命周期）递给 `entityInterpBracketAtSeries`，后者在 `size()!=1` 时以 `reason="ambiguous"` 拒绝 ⇒ 被回收复用的槽位完全不插值、保留原始快照位姿。修法：按 scene tick 解析唯一生命周期（`lifetimeAtTick`，firstTick/lastTick 包含式；0 个→新 reason `no-lifetime`；>1 个→仍 `ambiguous`）。实测 `S18-WINDOW=PASS`：ON 62,004 个 bracket **0 ambiguous**，变异恢复旧拒绝后 ambiguous 0→38,936 且 bracket 数逐字节不变；`CA02B-ENTITY-INTERP=PASS series=4222 dormant=1299 parent=0 check=PASS`，槽位读数 `brackets=528 resolved=33 multi_lifetime=507 recycled_resolved=12 no_lifetime=495 ambiguous=0`。报告 `docs/reports/S18-1-ENTITY-INTERP-LIFETIME-2026-12-08.md` |
| §19.2 | 狙击手开镜（deployed）攻击族 | **已实现 2026-12-08**（commit `596996ac`，已合入 `b9317b19`），详见 §19.1d |
| §19-7 | 动态 brush 角度错位 | **已修复 2026-12-08**（commit `74be59fe`+`40db6ac8`，已合入 `283f2ecb`），详见 §27.1 第 3 条 |

### 26.2 已核实根因、建议优先派工（按性价比排序）

| 优先级 | 来源 | 问题 | 为什么排在前面 |
|---|---|---|---|
| ~~P0-1~~ | §18.1 | POV几乎不能看（人物不动、突然闪现） | **已完成 2026-12-08（`f64f5f3e`）。**本行原判断有误：交互播放路径自 `f37ff5c6` 起已默认开插值，真缺陷是回收槽位的多生命周期被一律判 ambiguous，见 26.1 表 |
| ~~P1-1~~ | §19 | 蹲姿瞄准/开火动作叠加导致人物扭曲 | **已完成**：`05baae50`（合入 `02d2d9fe`）修蹲姿取档、w5-stance 补蹲姿装填并加 PREFIRE stance 守卫，`596996ac` 补开镜族 |
| ~~P1-2~~ | §19 | Heavy机枪windup第三人称不显示 | **已完成**（`fe7f6862`，w9/task-8）：`FxMinigun` 读 `m_iWeaponState==AC_STATE_STARTFIRING`，`GameplayFxReading::miniguns`/`minigunWindups`/`FxPlayer::minigunWindup` 落地 + selftest。**残余未定**：可见性未验（见 `S19.3-HEAVY-WINDUP-CLOSURE-2026-12-07.md`） |
| ~~P1-3~~ | §19 | 天空盒默认关闭+snakewater实测0三角形 | **已确诊 2026-12-08（`c547fac9`，报告 `S18.8-SKY3D-2026-12-08.md`）**。本行原判断"cluster 裁剪在已知地图上产出 0 个三角形"**方向错了**：不是簇挑错成员，而是天空面的三角形**从不进被筛选的那个集合**。`native/src/bsp_map.cpp:1303` 判为 skyFace、`:1353-1381` 生成 60 个三角形推进 `map.skyTriangles` 后 `continue`，而渲染端 `native_renderer_world.cpp:312`/`:1149-1164` 只筛 `map.triangles` ⇒ 命中的集合本身为空。实测两臂帧**逐字节相同**（`468c9238…`），该开关对画面零影响。修法见报告 A/B/C 三案（推荐 A：改用"距 sky_camera 距离/落在天空盒 bbox 内"），**未实施** |
| ~~P1-4~~ | §20 | UI窗口边缘拖拽分栏 | **已完成（`03fb6e3a`，合入 `0b8bbe7b`；main.cpp 接线 `150fd90d`）**。`kWorkspacePlayerPanelMinWidth=200`/`kWorkspaceViewportMinWidth=320`、`computeWorkspaceLayout` 第 5 参数 `panelWidthDip`、`clampWorkspacePanelWidth` 拖拽状态与命中带 ±6*scale，`WM_MOUSEMOVE` 转发那行是必需的（不插则产品里拖不动）。`D2D-SHELL-GATE=PASS checks=516`、变异（`minPanel=0.0f`）后探针 exit 1 报 3 条 `FAIL player width clamps up to the panel floor`。**未做**：真人鼠标实际拖一次（探针发合成消息，只证几何/clamp/状态机） |
| ~~P2-1~~ | §18.2 | 声音不管多远都很大 | **已确诊 2026-12-08（`c547fac9`，报告 `S18.2-AUDIO-ATTENUATION-2026-12-08.md`）**。原假设（听者长期无效）**不成立**：四种相机模式都在 sample 256 转 valid，无效窗口 ≤3.84 s，解释不了稳态现象。真因在 valid 分支的曲线与逐音效音量：`audio_timeline.h:106-107` 默认 `maxDistance=2048/rolloff=1.0`，`d>=2048` 硬静音；`audio_player.cpp:570-574` 只乘 `event.volume`（恒 1.0）——**逐音效 SNDLVL 在 `demo_header_sound.cpp:118-123` 读进临时变量后丢弃**，`DecodedSoundEvent` 里没这个字段。d=512 我方 −2.50 dB vs 上游 −23.06 dB（差 +20.56 dB）；d=1024 差 +23.06 dB；d=2048 我方静音 vs 上游 −35.1 dB。既有 A/B：`played=485 inaudible=393` vs reference `878/0`。**修复已合入（`b518d0d5`，合并提交 `802ad685`，2026-12-08 14:24；本句原写"已交付但未合"，已过期）**：曲线换成 `computeSpatialMixSourceLevel`（`audio_timeline.cpp:164-200`，`referenceRadius = 36 * 10^((level-60)/20)`，永不硬静音），`DecodedSoundEvent.soundLevel` 9 位已存（`demo_header_sound.cpp:128`）。门禁 `AUDIO-FALLOFF-CHECK=PASS cases=13`，A/B `played=60→77 inaudible=17→0`。合入前的顾虑：`verify-audio-content.sh:121-124` 把 cp_well tick 4650 钉成 inaudible，新模型下必然转红（task-31 的断言更新已随 `09c93af4` 合入。本机缺输入录像，完整内容门禁未复跑） |
| ~~P2-2~~ | §21 | 小地图黑边+打开时全屏高斯模糊 | **已完成**（`920c851d` / task-6）：cover fit 去黑边 + `TF2_BLUR_MINIMAP` 门控后处理。`MINIMAP-BLUR=PASS checks=9 failed=0`（`HF wide on=0.6896 off=2.6650 drop=74.1%`、`HF strip drop=100.0%`、`HUD panel=1092,12,160,160 equal_bad=0`）。**2026-12-08 产品接线**：普通回放默认只在大地图打开时模糊 3D 画面，HUD 后画，关闭时释放三个场景纹理。`M` 在 940×640 工作区及 2560×1440 全屏均实测一次分配、一次释放，像素门禁复跑 9/9 PASS。全屏打开时短测私有峰值 820.8 MiB、工作集峰值 543.2 MiB，属于模糊开启期间的峰值，未做长时压测。 |

### 26.3 需要本机实测才能从"疑似"确诊的（优先分配给F，成本相对低）

| 来源 | 问题 | 需要做什么 |
|---|---|---|
| §17.1 | 死亡后环境被剔除（角色悬空、背景只有天空） | **只确诊一半 2026-12-08**（r4-vitals 静态 BSP + lead 实测）。唯一入口 `native/src/world_material.cpp:769-804 clipWorldTrianglesByVis`（只拒 `cameraCluster<0` 或越界，不防 cluster 0 / 空 PVS 行），且 `main.cpp:23679` 的剔除早于 `:23819-23823` 的死亡相机应用 ⇒ 死亡当帧必滞后一帧。**实测反驳了"cluster=-1 也全裁"**：五个位置扫描里无簇位置一律 `state=unavailable … nothing can be hidden` 且 `drawnTriangles=98039`（全画）；A/B（tick 39200，`--no-world-vis-clip`）两臂帧逐字节相同 `e9b70d32…`。**静态 BSP 解析坐实了机制本身**：snakewater cluster 2643 自身 0 三角形、PVS 行只含自己、keptTris=0，leaf 4680 bbox 中心 (-3591.5,-2843.5,299.5) 落在天空盒体 x[-5763,-3087] y[-4744,-296] z[8,457] 内；自检 2940 个 cluster 的 PVS 行不含自身 = 0 个（解码正确）。**但"只剩天空"这个描述对不上**：位移面 199,616 三角形（全图 drawable 的 82.3%）无 cluster，`world_material.cpp:818-827` 无条件保留；运行时硬校验 `withoutCluster=63185`（占输入 64.4%）一个都没被裁 ⇒ cluster 2643 出来的是"地形在、建筑全没"。**决定性一步已做（K 节）**：leaf 4680 中心出图是「地形在、建筑全没、天空 90.8%」，而 tick 14025 的 cluster 1677（kept=32）在只切 `--world-vis-clip` 的 A/B 里天空 **81.4% → 15.8%**、81.05% 像素变化 ⇒ **PVS 裁剪确实是「只剩天空」的直接成因**，只是发生在死亡后 180–580 tick 的飞行段。另注：`--hidden-window` 或 `--capture-tick` 任一存在都会令 `g_workspaceCameraEnabled=false`（`main.cpp:8329-8330`），死亡剔除路径在抓帧模式下不可达，必须走 D2D 自动化夹具 |
| §19.7 | 卷帘门/动态brush角度错位 | ~~挑一个已知会转动的门/电梯类实体实测~~ **已实测并修复（2026-12-08，`74be59fe`+`40db6ac8`，见本表 §18.6 行与 §27.1 第3条）**；交互回放已由 `358895cb` 默认开启 |
| §19.8 / §18.3(关联) | medic/scout POV视角一直保持蹲姿 | 已接入按玩家记录的姿态与眼高变化点，Sultry POV、Snakewater STV 复测通过。Medic 和 Scout 的 POV 样本仍缺。见 §27.7 和 §27.9。 |
| §18.5 | 地板黑块具体复现材质 | 需要具体地图名+墙/地板材质名才能继续定位，三处已知修复点之外的边界情况 |
| §18.6 | 招牌旋转/场景错乱 | **已结案 2026-12-08（task-16/task-18，`74be59fe`+`40db6ac8`）**。两条路径**不可合并**：静态道具路是干净的（`bsp_map.cpp:116/213/215` 原始浮点 + `main.cpp:21346-21359`），坏的是动态 BSP brush 路（`main.cpp:1055-1069` 只做 (a,b,c)->(b,c,a) 列置换，`bsp_map.cpp:1279-1294 faceOrigin={0,0,0}` + `:1787-1789` 原始顶点，没人抵消 ⇒ 纯 yaw 下模型 +Z 落到世界 −X、行列式 −1）。实测 pl_upward tick 1200 的 func_door：prefix 64.2 半长在 Y（躺倒）→ postfix 在 Z（竖立），角点位移 (0,−68.267,+75.093)。**交互回放已默认开启**（`358895cb`），抓帧由显式参数控制 |
| §18.8 | 天空盒缺一块（2D/3D天空盒衔接处） | **2D 天空硬边已修**。Snakewater tick 14025 同机位，横跨两侧接缝的平均 RGB 差分别由 50.85→0.42、37.93→0.81（8 位色值），Pl Upward 天空门禁 17/17。**已确诊 2026-12-08（`c547fac9`，报告 `S18.8-SKY3D-2026-12-08.md`）**：缺口与 3D 天空盒**无关**——3D 天空盒默认关且开启后帧逐字节相同（`468c9238…`），它画不出任何东西的原因是天空面从不进 `map.triangles`（见 §26.2 P1-3）。**用户看到的梯形缺口应另查 2D 路径** `native_renderer_frame.cpp:698-751 drawWorldSkyBox`（12 三角形箱体、深度写关闭、钉在远平面、cube 由 6×512 六面重采样）——该路径本轮 **NOT RUN**，需另派 |

### 26.4 新功能缺口，工作量较大，需要先排期再开工（不是bug，是从未实现）

| 来源 | 问题 | 前置工作量提示 |
|---|---|---|
| §17.6 | 地图模式自动识别（KOTH/5CP/推车） | 全仓库零命中，`CTFObjectiveResource`/`CTeamTrainWatcher`从未解析，纯新开发 |
| §19 | Heavy拳套类近战武器显示修正 | 需要给武器引入"贴手形变"概念，不是简单挂接点调整 |
| §19 | 狙击枪栓独立动画 | 结论是"不存在枪栓bug"，若要做需要新增枪栓子部件的独立bone挂接，工作量大 |
| §20 | Spy隐身效果 | 需要先确认隐身netvar名字和透明度公式（要有`[S]`出处），且可能涉及半透明实体渲染通道这个前置基础设施缺口 |
| §17.7 | 伤害数字字号/黑色描边 | `HudPrimitive`/`SceneText`两个核心数据结构都没有outline字段，需要加字段+改着色器 |
| §17.8 | 全屏广播HUD两栏布局对齐参考图 | 功能骨架已有（两侧队伍栏+顶部比分类似参考图），但`--hud-broadcast`默认关闭是刻意设计，需要先决定要不要翻默认值 |

### 26.5 已确认不是bug，纯认知/沟通澄清（不需要排代码任务）

| 来源 | 问题 | 结论 |
|---|---|---|
| §17.9 / §19 | "这里为什么会有控制点" | 地图自带的`cappoint`美术标牌模型，跟真正的控制点逻辑实体是两个不同对象 |
| §18.3 | "研究TF2光照材质系统、查看cfg" | 播放器完全不读取TF2的cfg/mat_*/r_*变量，调整TF2的cfg不会改变播放器画面；已写入§7.5 |
| §18.4 | 对局数据面板需求 | 已存在的"数据·F8"是同窗口覆盖层，不是弹出新窗口；logs.tf面板是完全不同的、需要联网的功能，两者不要混淆（§22已经把"工作区内覆盖层"这部分需求做完，"弹出独立窗口"如果仍需要是一个新的小UI任务） |

### 26.6 本节不覆盖的项

## 27. 12-08 收口状态（lead，凌晨至午前）

> 本节回答一个问题：§26 排期表里那些项，今天到底落地了多少。每一项都带提交号和可复核的门禁读数；没有读数的不算完成。

### 27.1 今天已交付并已合入 `task/merge-all`

合入链：`220e1f29`（证据再钉）→ `e919203e`（interp）→ `b9317b19`（aim）→ `283f2ecb`（dynamic brush）→ `5cb306f6`（证据再钉）→ `a81e4e8b`（hud）。

| # | 项 | 提交 | 验收读数 |
|---|---|---|---|
| 1 | §18.1 POV 插值（task-14） | `ba53ff83`+`f64f5f3e` | `CA02B-ENTITY-INTERP=PASS series=4222 dormant=1299 parent=0`；`S18-WINDOW=PASS`，ON 62,004 bracket 中 0 ambiguous，变异后 38,936 ambiguous 且 bracket 数不变 |
| 2 | §19.2 狙击手开镜攻击族（task-15） | `596996ac` | `A12-GESTURE-SELFTEST=PASS` 138 条（+58）；`A12-GESTURE-LAYER=PASS` 9 变异全红、alpha/beta pin 逐字节不变；F 段在产品 exe 上取得 3 条 deployed + 同 trace 4 条未开镜对照 |
| 3 | §19-7 动态 brush 旋转（task-18） | `74be59fe`+`40db6ac8` | `DYNAMIC-BRUSH-ROTATION=PASS checks=40 failures=0`；帧对实测 prefix 偏移 (−46.08,−64.03,+8.08)（64.2 半长在 Y = 躺倒）vs postfix (−46.08,+4.24,−67.01)（64.2 在 Z = 竖立），corner-fit 分离 55.9/58.2 地图单位 |
| 4 | §20b Spy 隐身 | `a58756ff`（诊断，未实现） | **SCHEDULE-BLOCKED**：netvar 读得到但语料恒 `m_flCloakMeter=100.0`/`m_nPlayerCond=0`，`TF_COND_STEALTHED` 在 `SPY-OFFHAND-2026-12-06.md:277` 已实证零出现 ⇒ 无 ON 态样本可验收 |
| 5 | §17.3b HUD 读错实体（task-19） | `d5b117d9`（修，合入 `a81e4e8b`；诊断 `90b1bb35`） | verdict (c) 已修：位姿来源各自发布 `g_hudPoseEntity`。缺陷配置 target 行 c1 `--pane-mode 0 third` 13/13/13/13→9/9/9/9、c2 `--chase-camera` 9/13/13/13→9/9/9/9、c2ws 同、全屏第三人称首帧 13→9，读数随之 `HP 125 AMMO 0/25`→`HP 200 AMMO 5/20`；不回归四档（全屏 POV 9/9/9、STV 工作台 11 行、STV 全屏 chase 11 行、手动跟随）；位姿未动有 `captures/pose-identical.txt` 逐字段证明；`HUD-LIVE-CHECK=PASS` 136 OK / 0 FAIL 与 `L14-CHASE=PASS` 12 OK 六帧哈希不变（注意 hud-live 在 `--debug-camera` 下工作台臂不可达，对该改动是 inert 的，回归证据不等于修复证据） |

**合并 §17.3b 修复后的复核**（`a81e4e8b` + `1806943d`，12:30:27→12:37:39，owner lock `lead-postmerge2`）：先重建 `tf2_demo_native demo_open_probe entity_interp_view_probe`（rc=0，exe `fbef5342…`、probe `183d4950…`/`422e460a…`），再跑三门 —— `A12-GESTURE-LAYER=PASS`（D 段两族 pin 逐字节不变 `dcdd0ba7…`/`1ffb8958…`，`--gesture-layer off` 仍复现 alpha pin，F 段 deployed 族在真实录像上 3 条 + 未开镜对照 4 条）、`DYNAMIC-BRUSH-ROTATION=PASS`、`CA02B-ENTITY-INTERP=PASS series=4222 dormant=1299 parent=0`（红控制三段全绿）。日志 `D:/tmp-lead/postmerge2/`。

**合并 §18.2 音频衰减修复后的复核**（`802ad685` = Merge task/audio-falloff，14:24:54→14:34:31，owner lock `lead-postmerge3`）：重建 `tf2_demo_native demo_open_probe entity_interp_view_probe`（rc=0，exe `022533e6…`、probe `c90a78cb…`/`422e460a…`），跑 7 门 —— `A12-GESTURE-LAYER=PASS`（14:24:59→14:28:56）、`DYNAMIC-BRUSH-ROTATION=PASS`、**`AUDIO-FALLOFF-CHECK=PASS`**、`CA02B-ENTITY-INTERP=PASS series=4222 dormant=1299 parent=0`、`VERIFY-FAST=PASS`；两门红是**输入缺失**不是回归 —— `VERIFY-AUDIO-CONTENT=FAIL (no pinned input)`（缺 `autorecord_2026-07-16_12-41-25.dem`，task-31 已报 NOT RUN）、`VERIFY-AUDIO=FAIL (assertions_bad=39)`。**39 条已证 pre-existing**：在未含音频分支的 `d4513c5a` 上跑同一脚本得 `assertions_ok=117 assertions_bad=39`，两个 FAIL 集合 `diff` 为空、OK 计数同为 117（日志 `D:/tmp-lead/base-audio-verify.log` vs `D:/tmp-lead/postmerge3/verifyaudio.log`）。

### 27.2 今天验出的、之前被误判的事实

1. **§18.1 不是"翻默认值"**。§26.2 P0-1 写的"只需翻默认值"是错的：`native/src/main.cpp:8293-8300` 自 `f37ff5c6` 起就有 `const bool defaultPlayerInterp = interactivePlayback && !g_cliEntityInterpSpecified;`，交互播放早已默认开插值。真缺陷在 `native/src/main_entity_snapshot.cpp:7-41`：把槽位的**全部生命周期**递给插值器，后者在 `size()!=1` 时拒绝 ⇒ 被回收复用的槽位保留原始快照位姿，这才是"卡住再跳"。
2. **`ca02b` 的自检臂从 `3140896e` 起就没生效过**（`ba53ff83`）。原因是 `grep -qx 'SELF-TEST OK: ...'` 对 CRLF 文件永不匹配，所以那 146 条 pin 是"写下来但没人执行"的数字。修 CRLF 后 pin 才真正执行，随后按新代码重钉为 148/4222/1299/0。
3. **`ca02b` 门没有默认二进制路径**。它要求显式 `--exe/--exe-sha/--probe/--probe-sha/--interp-probe/--interp-probe-sha`（`ca02b-entity-interp-check.sh:37-49`），裸跑会 `rc=2 reason=exe-unverified`。合并树里第一次跑出 `check=PASS` 但整体 FAIL 是 **probe 二进制没重建**（旧 probe 只报 146 条），不是代码问题。
4. **`TF2_NATIVE_TRACE` 必须是 Windows 路径**（r6-brush 抓帧时踩到）。`native/src/main_trace.cpp:93` 把值直接拷进宽缓冲、不做 MSYS→Windows 转换，所以 `/d/...` 会让 trace 通道**静默地什么也不打开**，进程 rc=0 却没有 trace 文件。用 `cygpath -m` 转换，并把"缺 trace"当硬失败。
5. **§18.2 的"听者长期无效 ⇒ 全程满音量"是错的**。四种相机模式都在 sample 256 转 valid，无效窗口 ≤3.84 s；真因是 `audio_timeline.h:106-107` 的 `maxDistance=2048/rolloff=1.0` 曲线加上逐音效 SNDLVL 被丢弃（`demo_header_sound.cpp:118-123`），在 512/1024/2048 三个距离上分别比上游参考响 +20.56 / +23.06 dB 或直接静音。见 `S18.2-AUDIO-ATTENUATION-2026-12-08.md`。
6. **§18.8 的"cluster 裁剪在已知地图上产出 0 个三角形"方向是错的**。不是簇挑错成员，而是天空面的三角形从不进 `map.triangles`（`bsp_map.cpp:1353-1381` 把它们推去 `map.skyTriangles` 后 `continue`），渲染端却只筛 `map.triangles`。实测开/关两臂帧逐字节相同 `468c9238…`。见 `S18.8-SKY3D-2026-12-08.md`。
7. **§19.8 的"medic/scout 蹲姿读取卡住"落在保留量预算上，不是解码链坏**。逐包更新与精确到 tick 的读出都在，是 flush 每 8 checkpoint 清表 + archive 只 thin 到 96 个快照导致 `maxGap` 达 1035/2757 tick。另发现越界请求 tick 仍被标成 `available` 且 `resolved==tick` 的独立缺陷。见 `S19.8-CROUCH-POV-2026-12-08.md`。
8. **§17.1 的"眼点落进无簇位置 ⇒ 世界被全裁"只对了一半**。实测五个位置扫描里"无簇"一律 `state=unavailable` 且全画（`drawnTriangles=98039`），`--no-world-vis-clip` A/B 两臂帧逐字节相同 `e9b70d32…`。只有"cluster 合法且 PVS 可见集极小"才会大量裁，**该位置 2026-12-08 已找到**：snakewater cluster **2643**（leaf 4680 bbox 中心 `-3591.5,-2843.5,299.5`，自身 0 三角形、PVS 行只含自己）实测 `hiddenTriangles=34517 == clusteredTriangles`、`drawnTriangles=207844`（无簇全留）。**但 K 节的 A/B 补上了另一半**：tick 14025 cluster 1677（kept=32）只切 `--world-vis-clip` 就让天空从 **81.4% 降到 15.8%**（81.05% 像素变化）⇒ 「只剩天空」也是 PVS 裁出来的，只是不在死亡瞬间而在飞行段；「相机穿墙」假设已被否证（solid 眼点 `(664.0,-109.2,53.8)` 画面正常）。另：`--hidden-window`/`--capture-tick` 会关掉工作台相机（`main.cpp:8329-8330`），死亡剔除路径在抓帧模式下不可达。
9. **task-11 的"heavy 从未被画"是错的**。`evidence/outline/on.trace` 里 `models/player/heavy.mdl` 出现 34 次，9 个职业模型全在（soldier=57 sniper=37 demo=37 medic=37 heavy=34 scout=31 spy=31 engineer=19 pyro=7）。旧 argv 下的 `poseWorld=3 poseBind=12` 是调用伪影，修正 argv 后 `submitted=15 silhouettes=6 poseWorld=15 poseBind=0`、bodyless=0。残余 `classFallback=14` 是设计（demo 网络态对玩家身体没有 `m_nModelIndex`），`mismatched=0` 说明映射正确。

### 27.3 仍然开着的

| 项 | 状态 | 卡在哪 |
|---|---|---|
| §20b Spy 隐身实现 | 半透明实现通过第一、第三人称实录对照，发布门禁待跑 | `TF_COND_STEALTHED` 是 bit 4。Pl Upward 实录 92 个 ON 边，可用 entity 18 server tick 18150–18948。Source 参考为 `tf_player_shared.cpp:7655` 隐身渐变、`c_tf_player.cpp:1955` 世界材质代理及 `tf_viewmodel.cpp:394` 第一人称代理。 |
| §19.3 windup 可见性 | **已取证：看得见（2026-12-08，task-20，`b3759d99`+`0dfa5e5c`，合入 `aa883a4f`）** | 固定 debug 机位 `--debug-camera 4778.4 -1714.4 102.8 1.9 -32.2`（两臂 276 行 `scene: camera` 逐字相同）、服务端 45600 = 播放 35280、唯一变量 `--gesture-layer`：整帧 860,784 px 里 Δ>0 **5,330**（0.62%）、Δ≥16 **3,971**，**全部落在角色外包矩形 (598,263) 71×135 内**；框角色的固定矩形 (433,130) 400×400 给出 `maxΔ=176 meanΔ=51.31`，矩形外 (0,540) 200×120 **24,000 px 全 0**；同帧 `digest: ent=7` 的 `seq=115`/`cycle=0.134473562` 两臂相同而 `bonesHash` 由 `8ca755d7…` 变 `77e2322b…`。**四处限定**：①抓帧点距首播 291 tick = 第 8 次 restart 的保持段（不是 spoolup 首播）；②语料只有 snakewater 1 个窗口（pl_upward 13 个未取证）；③主证据是 `--player-weapon-attach off` 基线（画面无枪，纯姿态），产品默认外观见报告 §5.5；④`--gameplay-fx` 两臂像素 `maxΔ=0`（`main.cpp:17311-17314` 手势层开着时读数照算，设计如此）。另立一节记 follow 机位下模型与相机相交（不构成可见性证据） |
| §18.8 天空盒缺口 | 已修并完成 Snakewater、Pl Upward 抓帧复核 | Snakewater 天空区域的 30 个 BSP 面均为天空材质，背景由 36 个静态道具绘制。Pl Upward 绘制 1701 个 BSP 三角形和 60 个道具。六面方向及材质变换修正后，Snakewater 梯形接缝的平均 RGB 跳变由 27.12 降至 0.09。见 §27.7。 |
| §18.2 音频衰减 | **已合入 `802ad685`（2026-12-08 14:24，合并后 7 门复核见 §27.1 末段）** | 曲线已换成 `computeSpatialMixSourceLevel`（`audio_timeline.cpp:164-200`，`referenceRadius = 36 * 10^((level-60)/20)`，`gain = min(1/relative, 1)`，**永不硬静音**），soundlevel 9 位已从 `demo_header_sound.cpp:128` 存进 `DecodedSoundEvent.soundLevel`。门禁 `AUDIO-FALLOFF-CHECK=PASS cases=13`；A/B `played=60→77 inaudible=17→0`。**合入前的顾虑**：`verify-audio-content.sh:121-124` 把 cp_well tick 4650 钉成 inaudible，新模型下必然转红 ⇒ task-31 配套改断言；`verify-audio.sh` 的 117/39 漂移已确认 pre-existing（`db81cf59` 上同样），先追来源不重钉 |
| §19.8 蹲姿读取冻结 | 已修复，当前 Release 实录探针复测通过 | 姿态与眼高按每名玩家的记录变化点重放（350497d5、2ab4d0f0、becce41f）。Sultry POV 下蹲及起身、Snakewater STV 眼高变化、两个录像的回跳都已复核。Medic 和 Scout 的 POV 样本仍缺。见 §27.7 和 §27.9。 |
| §17.1 死亡剔除 | **已提交 `b4442e6a`，固定机位复测通过** | 完整机制：死亡后换镜头飞行段把眼点扫过 PVS 极小的**合法** leaf（最坏 tick 14025 的 cluster **1677**，kept=**32** = 带簇的 0.093%），`clipWorldTrianglesByVis` 把带簇三角形裁到只剩几十个 ⇒ 观感「角色悬空 + 背景只有天空」。**决定性 A/B（只切 `--world-vis-clip`）**：天空占比 **81.4% → 15.8%**，**81.05%** 像素不同、`maxΔ=229`。死亡瞬间本身健康（16 帧 kept 9,307–13,248 = 27%–38%，r4 报告 J 节），**问题在死亡后 180–580 tick 的飞行段**；「相机穿墙」假设已被否证（solid 眼点 `(664.0,-109.2,53.8)` 画面正常，`cameraCluster=-1` ⇒ keepEverything）。见 `S17.1-DEATH-CULL-2026-12-08.md` H/I/J/K 节及 §27.5。实际死亡换镜头全程与双窗格仍待复测 |
| `verify-all.sh` / `verify-release.sh` | 未跑 | 全链成本小时级，只在合并前跑一次。本轮已过：12 门套件（09:41:53→10:58:59，12/12 PASS）+ 合并 hud 后的三门（12:30:27→12:37:39：`A12-GESTURE-LAYER=PASS`、`DYNAMIC-BRUSH-ROTATION=PASS`、`CA02B-ENTITY-INTERP=PASS series=4222 dormant=1299 parent=0`，exe `fbef5342…`，probe 已重建 `183d4950…`/`422e460a…`） |


§25.4/25.7/25.8已有的task-11/12/13（entity提交/网格表OOM/viewmodel不绘制）和skinned顶点盒决策（已裁决选项A，**已交付 `8c70bb04`**）不在本节重复，按§25原有优先级执行；§16（UI方案乙Direct2D自绘）、§15（文档治理）、§23（提交颗粒度规则）同样不在本节范围，各自独立跟踪。


### 27.4 文档更正记录（2026-12-08 14:50，只改文字、不改结论之外的内容）

按 §0.1 "文档与实测冲突以实测为准并立即修正文档"，给下列过期段落加了【更正】注或改了状态，原文全部保留：§17 第1条（死亡剔除）、§18 第1条及其小结（POV 插值）、§18 第2条（音频）、§19 第6条（天空盒）、§19 第7条（卷帘门）、§19 第12b条（蹲姿）；§26.2 P2-1、§27.3 音频行改为已合入 `802ad685`；§26.3 卷帘门行改为已修复；§26.2 P2-2 补记"模糊只能靠环境变量打开、且没有大地图打开判断"。备份：`D:/TF2_Native_Worktrees/_scratch/MASTER-TASKLIST.bak-20261208-1450.md`。

### 27.5 默认渲染、死亡镜头与低内存帧率（2026-12-08）

- `358895cb`：交互回放默认开启基础模型光照和动态 brush。Sunshine 静音对照捕获 16 个动态模型，显式关闭时为 0，brush 计数两臂平衡。低内存档中位帧率 29.64 → 29.60 FPS，私有内存峰值 745.4 → 748.2 MiB。
- `b4442e6a`：用最终镜头位置做 PVS 裁剪，低于带簇三角形 5% 的可见性结果回退到全绘。Snakewater tick 14025、cluster 1677 固定机位，绘制三角形 207,876 → 242,361，裁掉三角形 34,485 → 0。工作区另外在 Snakewater tick 20535 验证死亡后切击杀者、切队友与原地停留三种实际回放路径。原故障飞行段仍待动态像素对照。双窗格 BSP 可见性见 §27.6。
- `44a4cf61`：交互低内存档从 30 改为 60 FPS 目标。`0e3d4ae1`：动态 brush 复用单候选属性查询，去除排序及临时分配。Sunshine 首个场景 16 行 brush 位姿与改前一致，旋转门禁 40/40。
- 最终静音工作区短测（940×640，低内存档，含切人、暂停恢复与跳转）。Sunshine 中位 56.94 FPS，帧间隔 P95 20.10 ms，私有/工作集峰值 755.2/511.7 MiB。Snakewater 中位 56.10 FPS，帧间隔 P95 22.20 ms，私有/工作集峰值 893.9/598.4 MiB。Sunshine 相对默认开启前同流程私有峰值增加 9.8 MiB。
- 每份录制 8 次可配对切人。Sunshine 镜头响应 P95 31.2 ms，完整持枪 P95 68.2 ms。低配第二台机器、长时间运行、正常设备音频和全量发布门禁仍待验证。原始读数在 `.scratch/lighting-brush-ab/`。

### 27.6 双窗格世界可见性

- 双窗格 BSP 使用两个镜头 PVS 的并集并共用一份索引缓冲。Snakewater tick 14025，簇 2107/2179 保持裁剪，绘制 216,015 个三角形。簇 2107/1677 触发 5% 下限，输出与显式关闭裁剪逐字节一致，绘制 242,361 个三角形。
- Sunshine 低内存档，940×640 静音双窗格短测中位 57.90 FPS、帧间隔 P95 19.40 ms、私有峰值 744.2 MiB、工作集峰值 522.4 MiB。该短测右窗主要在无 PVS 的轨道视角，双人跟随成本仍待测。静态道具另有独立预算和选取流程，仍只按主镜头选取。

### 27.7 本机复核（2026-12-08）

- Spy 隐身：MSVC Release 构建通过，`temp_effect_probe --gameplay-fx` 的 `cloak=1 status=pass`。Pl Upward 实录 entity 18 的隐身区间为服务端 tick 18150–18948。新增 `--gameplay-fx-parts cloak` 单独选择隐身，默认 `all` 包含隐身。复测播放 tick 7460，`none` 无隐身 trace，`cloak` 在解析到的服务端 tick 18295 为主体和所持物提交 0.05 不透明度。相同固定机位的两张 944×481 抓帧有 20,281 个像素变化，差异包围盒为 [363,78]–[533,402]。第一人称用 koth_bagel_rc11 的 testdemo111.dem 实录，entity 1 隐身区间为服务端 tick 3345–3618。在播放 tick 1490（服务端 3596，取样快照 3543），cloak 档武器和手臂不透明度为 0.5，none 档无隐身调用，两张 944×481 抓帧相差 76,217 个像素。播放 tick 1350 仍读取隐身前的快照，此延迟属于 §19.8 的快照保留问题。
- 3D 天空盒：Pl Upward 在 `--world-sky-3d on` 下实测 1701 个三角形、2 个批次，抓帧成功。Snakewater 的地图判据改动仍待验证。
- 蹲姿快照：Snakewater 实测 96 个归档快照，最大间隔 1035 tick。256 个覆盖率样本中 255 个只命中检查点。探针估算归档快照占 1,028,167,270 字节，交互模式的实际落盘成本与 512 档仍待测。
- 蹲姿动画改用按玩家记录的姿态变化点。Sultry 实录的归档快照一直停在 959，探针仍读到 tick 1209 下蹲、1305 起身，回跳 1227 重读同一状态。产品追尾抓帧日志确认 entity 9 在站立快照上选中 crouch 动画。STV 被跟随玩家的视点高度、长录制上限和发布门禁待验证。
- STV 跟随眼高复测：Snakewater entity 4 的分屏第一人称在归档快照始终为 10320 时，场景 tick 10832、10960、11170 分别采用 47.9690、68.0001、45.0000，播放 tick 850 抓帧成功。主视窗跟随和追尾共用该眼高读取，主视窗单独实录与长录制预算仍待复核。
- 3D 天空盒 BSP 筛选按 Source 的 sky_camera 区域和 PVS 取面。Release 抓帧验证 Pl Upward 区域 2 有 718 个面，仍上传 1701 个非天空材质三角形。Snakewater 区域 37 的 30 个面全为天空材质，有 36 个静态道具候选（包括森林背景模型），所以刷面通道仍为 0 个三角形。缺失的画面接下来需要天空盒道具渲染。
- 3D 天空盒静态道具已接入。Snakewater 同机位播放 tick 1200：开启后提交 36 个道具、绘制 3 个材质批次，森林背景按 $color2 着色，开关两帧相差 125,507 像素。关闭帧与接入材质前逐字节一致。Pl Upward 同一开关下绘制 60 个道具（26 个材质批次）和 1701 个 BSP 三角形。这个高机位的天空背景仍能看到独立的梯形色差；全量发布门禁和天空其它视角待验证。
- Snakewater 高机位的梯形色差已修复。按 Source MakeSkyVec 对齐六个面，并采样侧面 VMT 的 $basetexturetransform（V × 2）。相同机位跨接缝 171 行的平均 RGB 跳变从 27.12 降至 0.09；Release 构建通过，Snakewater 仍绘制 36 个天空盒道具，Pl Upward 仍绘制 1701 个天空盒三角形及 60 个道具。
- 地板黑块复核：旧证据 Process STV 播放 tick 30000、1264×681、原机位 (1234.7,292.4,657.9)，旧帧指定矩形近黑像素 97.31%，当前同尺寸同机位为 0%，三点均定位到 CONCRETE/CONCRETEWALL012D。12 月 7 日反馈仍需原图或录像时间点才能核对是否同一处。
- 长录像姿态记录：146.9 MB Upward POV 43,039 行，91.0 MB Process STV 35,231 行，均低于 131,072 行上限。离线探针峰值私有内存分别为 1,629.7 MiB 与 1,435.8 MiB，包含实体归档与资源解析。Process 在最后记录 tick 169780 可读取姿态，越界到 200000 返回无数据，回跳 150000 仍得到原结果。
- 主视窗第一人称跟随定向回归通过。Snakewater 指定 entity 4，镜头 trace 采用 recorded-stance 的 68.0001 眼高（写入 tick 10350），播放 tick 850 抓帧成功。最新版 world_material_probe --self-test 也通过。
- 死亡镜头复测：Snakewater 播放 tick 3318–3847 逐帧抓取，trace 复现服务端 tick 13638 的死亡、target 3 和导演过渡。第一人称裁剪开／关 530 对帧逐像素相同。原故障机位 (2136.9,-649.9,65.0) 另做双臂，cluster 1677 只保留 32/34,517 个带簇三角形，触发下限并绘制全部 242,361 个三角形，开／关抓帧 SHA256 相同。第三人称脚本模式镜头标记 held，未复现原飞行轨迹。

### 27.8 Process 纹理与工作区复测（2026-12-08）

- `49f58cac` 恢复未分析录像的时间轴并让工作区内的「分析结果」打开浮窗。`d2d_shell_probe` 共通过 563 项检查，覆盖播放 tick 映射、浮窗结果行索引和 Esc 关闭后仍处于播放器。真实抓帧使用了诊断窗口。
- `4fc28af2` 默认在像素着色器中按未折叠 UV 平铺材质。Process 的同录像同机位对照中，播放 tick 41 的外墙及 tick 10975 的墙面、坡道周边和地面均改善。桌面对比版不设置 `TF2_NATIVE_UV_PS` 时，tick 10975 抓帧与修正路径的显式开启帧 SHA256 一致。补充截图里近距离的 BATTLEMENT 楼梯视角仍待比对。
- Process 播放 tick 41 切至 Nicholas 第一人称并使用交互默认的 Basic 光照，两个桌面包的近、远岩石均显示纹理。对应的两个 21×21 像素取样区近黑像素均为 0，中心 RGB 分别为 `146,135,142` 和 `192,179,180`。原截图为更早的构建，纯黑岩石在现有两个桌面包中均未复现，远处地形仍有一段黑带。
- Snakewater 双窗格实录中，副窗跟随 entity 4，主窗跟随其他玩家（含 entity 7）。一次主窗 PVS 裁剪里，副窗的簇多保留 839 个三角形。18 次采样之间的区间帧率为 48.7–59.1 FPS，进程私有内存峰值 904.2 MiB，工作集峰值 598.9 MiB。这组数据来自本机，第二台低配机器仍待测。

- 真实设备音频复核：本机 WinMM 设备 0（Realtek）通过打开、写入、重置、释放和关闭。桌面 HUD 最新版播放 Process 录像至 tick 402，设备打开 147 次全部成功，播放 147 个音频事件，资源缺失为 0。该项验证设备输出链路，音量和空间衰减的听感仍待复核。
- 本机长播复核：桌面全屏 HUD 最新版在 1280×800 工作区静音播放 Process，182 次采样覆盖 181.9 秒，播放 tick 从 28 推进到 12154，正常退出。按约 1 秒区间计算帧率，中位数 57.65 FPS，第 5 百分位 36.40 FPS，私有内存峰值 2845.8 MiB，工作集峰值 896.4 MiB。第二台低配机器和整段录像播放仍待验证。
- 整段录像复核（30c78313）。最新版在 1280×800 Direct2D 工作区静音以 8 倍速播放 Process，最后一 tick 为 107553，连续三个约一秒采样停在该 tick，关闭后的退出码为 0。采样覆盖 204.6 秒，区间帧率中位数 51.29 FPS，私有内存峰值 2956.5 MiB。整段正常速度和第二台低配机器仍待验证。

### 27.9 比赛时间轴与工作区第三人称复核

- 比赛时间轴（8e9ada5c）。使用现有 MSVC Release 构建运行 match-timeline-check.sh 的临时路径适配版，五项检查全部通过。Process 165 条、Snakewater 109 条击杀逐条对齐回放 tick，Snakewater 探针与播放器分析均得到 5 回合、109 条击杀及偏移 1。桌面测试包使用同一 Release 可执行文件，SHA256 与构建和包内身份文件一致。
- Snakewater 正常速度的 Direct2D 工作区回放。主窗第三人称实际跟随 entity 2，它在播放 tick 111 死亡后切到 entity 9。回放经过服务端 tick 13638 和 14025，镜头仍跟随 entity 9。原故障的 target 3 飞行轨迹未复现，其最差机位的固定对照见 §27.7。
- 当前 Release 姿态复核。Sultry entity 9 在快照仍为 tick 959 时，于 tick 1209 下蹲、1305 起身，回跳 1227 仍返回蹲姿和眼高 45.0000。Snakewater entity 4 在快照仍为 10320 时，于场景 tick 10832、10960、11170 分别读到眼高 47.9690、68.0001、45.0000，回跳 10832 返回同样读数。两个探针均以退出码 0 结束。
- Process 正常速度整段回放（8e9ada5c）。本机 Direct2D 工作区静音播放，约 26 分 57 秒到结尾，最后四个采样均为 tick 107553，关闭后退出码 0。1604 个采样中，私有内存峰值为 2957.9 MiB，工作集峰值为 895.7 MiB。第二台低配机器仍待复核。
- Snakewater 第三人称逐帧复核（8e9ada5c）。使用旧版 Win32 外壳的抓帧入口，以第三人称追尾跑播放 tick 3318–3847。两次均复现服务端 tick 13638 的死亡与导演切到 entity 3。世界可见性裁剪开关两臂各 530 张画面，按帧 SHA256 全部相同。渲染使用第三人称追尾机位，原报告记录的第一人称导演插值机位另有 §27.7 的固定对照。
- Sultry POV 音频离线复核。使用 Release 导出探针对播放 tick 900 起的 400 tick 分别按录制位置和无监听位置混音，两组均播放 74 个事件并缺失 9 个音频资源。按录制位置与无监听位置的左右声道 RMS 分别为 926.7/4997.5 和 9589.1/8921.0（16 位 PCM），削波样本分别为 3091 和 9459。探针应用监听位置，播放器实机转向和听感仍待验收。


## 28. 默认画质改为 DA 档 + 清除无出处光照常数（2026-12-09 16:33 所有者指示）

- 计划：`docs/reports/DA-TIER-DEFAULT-PLAN-2026-12-09.md`；完整光影研究稿 `FULL-LIGHTING-RESTORATION-PLAN-2026-12-09.md` 顺延为后续更高档。
- 就绪队列：DA-0 档位骨架（`--lighting-preset da` 设为默认）→ DA-1 世界着色 / DA-2 材质 / DA-3 静态道具 / DA-4 人物武器（并行）→ DA-5 输出质量（4×MSAA，带帧率测量）→ DA-6 默认翻转与两族 pin 带归因重钉 + 所有者目视。
- [x] **DA-6 两族画面复核与重钉**。所有者已确认 alpha 64161 和 beta 26866。A8、A11、A12 的两族门禁采用 DA、4×MSAA 和 WARP，复测逐字节匹配。像素变化和散列见 [12 月 9 日项目状态](PROJECT-STATUS-2026-12-09.md)。
- 清除对象（`[S]`、`[DA]` 均无出处）：`0.62+0.38*N·L`、`0.12*pow(N·H,32)`、环境反射 `0.22`、`tangentNormal*0.5`、写死光方向 `(0.35,-0.45,0.82)`；世界光归一化与整图补偿两项先核实再定。
- **所有者裁决（2026-12-09 16:37）**：LT-2/LT-3/LT-4 在 DA 档中**关闭**，做纯 DA 效果；三项代码保留，仅在 `clean-matte`/`default` 档可用。DA 档验收须证明三项未生效，并有"强制打开任一项则门禁变红"的变异。

## 29. 播放流畅度 P-1~P-4（2026-12-09 18:26 所有者裁决：登记 P-1~P-4，先做 P-1、P-2）

计划与出处：`docs/reports/PLAYBACK-SMOOTHNESS-P1-P4-PLAN-2026-12-09.md`。结论：DA 流畅的原因不在解析器，在每帧小数 tick 插值（含相机，`[S] engine/cl_demo.cpp:1452-1568`）、数据常驻内存、帧节奏。

- [x] **P-1 相机插值**（已落地 `d59ef6dd`，`cameraInterp` 交互默认 on；Sultry POV 眼位停顿帧占比 27.07% → 4.14%，待所有者 A/B 观看终验）。
- [x] **P-2 帧节奏**（联动 SM-5 实测通过）：`45process.dem` 活跃回放（`--audio-disabled`，240 Hz `vsync=0`）实测 `avgFrameMs` `15.65 ms → 7.98 ms`（`p95 16.96 → 9.27 ms`，`p99 22.84 → 10.16 ms`，稳态窗 `maxFrameMs 10.65 ms`，无新增 >25 ms 尖峰）；待所有者桌面包终验。
- [x] **P-3 非玩家实体插值**（交互默认开启；Process 完整扫描保留 453,454 行、555 个序列，未触及容量上限；两组抓帧与本轮 DA 基线一致）。
- [x] **P-4 播放取数紧凑轨迹**（交互播放读取位姿及模型、显隐、动画轨迹；普通大小的归档窗口在后台解码增量；Process 实录和两组抓帧已验证）。
- 与 §28 互不阻塞；P-2 测量数据同时供 DA-5 帧率判断。
- 本节及计划文件已进入基线提交 `b101e27c`。
- P-1 代码已提交 `d59ef6dd`，Sultry POV 眼位停顿帧占比 27.07% → 4.14%，所有者 A/B 待验收。P-2 代码已提交 `e99802ec`，验收读数见 [12 月 9 日项目状态](PROJECT-STATUS-2026-12-09.md)。
- P-2 性能门槛已随 SM-5 主线程 CPU 削减解开（主线程 CPU `12.95 ms → 5.61–5.87 ms`，稳态 `avgFrameMs 7.98 ms`，`p99 10.16 ms`）。

## 30. 卡顿复盘、动作衔接、设置界面、时间轴与异常检测（2026-12-09 22:50 所有者指示）

计划与出处：`docs/reports/SMOOTHNESS-ANIM-UI-TIMELINE-DETECT-PLAN-2026-12-09.md`。设计预览：`artifacts/ui-design/settings-timeline-preview-2026-12-09.html`（桌面副本 `C:\Users\Administrator\Desktop\TF2播放器设置与时间轴预览-2026-12-09.html`）。

结论：还卡的主因是动画 cycle 仍按整数 tick 推进（`animation_clock.cpp:133-143`，`main.cpp:19865, 20053`）和每帧主线程 CPU 12–15 ms；动作衔接差是因为没有序列交叉淡化（`[S] sequence_transitioner.cpp:17-115`，我们 `main.cpp:20046-20050` 直接 cycle=0）和速度估计分子分母时间轴不一致（`main.cpp:19874-19884`）。

- [ ] **SM-6** 已采集正式包六组 PresentMon 数据。ETW 报告事件丢失，读数暂作参考。
- [ ] **SM-1** 交互播放的小数 tick 动画时钟已接入。探针与两族旧档抓帧通过，所有者 12-10 通过画面验收。实录中重复整数 tick 时的四肢步长仍待量化。
- [x] **SM-2** 交互播放的动画速度按同一服务器小数 tick 上的 0.1 秒位移窗口估计。Bagel 18 段匀速跑动的速度变异系数中位数从 20.6% 降至 4.4%，两族旧档抓帧逐字节一致。[实录读数](PROJECT-STATUS-2026-12-09.md)
- [x] **AN-1** 正向交互播放已接入序列交叉淡化，所有者于 12-10 通过画面验收。修复旧序列淡出时的步态相位，沿用切换前的播放速率推进。三个淡出时点的骨骼位移回归、姿势混合探针、Snakewater 0.5× 实录与 Release 构建均通过，alpha 和 beta 抓帧与基线逐字节一致。
- [ ] **AN-2** 现有开火、换弹手势采用 Source 的零淡出。12-10 Release 的手势探针通过，Snakewater 第 10338 tick（实体 10）记录开火，第 10346 tick（实体 15）记录换弹收尾。待所有者目视决定是否引入 0.15 秒淡出。
- [x] **SM-3** 交互播放按最近 5 帧的间隔均值推进。Bagel 0.5× 的两个连续片段相关系数从约 0.999 降至 0.55–0.56，两族旧档抓帧逐字节一致。[实录读数](PROJECT-STATUS-2026-12-09.md)
- [x] **SM-4** 加载阶段预热全部模型与装备（已在 `main.cpp` `interactivePlayback && preset != LowMemory` 路径去重预热全量 `prepareCandidates` + 9 职业模型；`/W4 /WX` 编译通过，实录耗时未重跑）
- [x] **SM-5** 主线程每帧 CPU 削减到 ≤8 ms（2026-12-16 Passes 1–9 落地并实测）：`45process.dem` 活跃回放（`TF2_FRAME_PACING_LOG=1 --audio-disabled`）主线程 CPU `12.95 ms → 5.61–5.87 ms`（-56%），稳态 `avgFrameMs` `15.65 ms → 7.98 ms`（-49%），`uploadMs` `5.869 ms → 0.898 ms`（-85%），`p95` `16.96 → 9.27 ms`，`p99` `22.84 → 10.16 ms`；优化涵盖静态道具 BSP 光照/绘制模板缓存、`EntityFieldCache` 打包与单遍 `applyInterpolatedPose`、2048 槽动画采样缓存 + poseGrid 跳过冗余基线采样、`WearableSlotCapture` 按槽索引、关闭透视时跳过轮廓构建、以及 1024 槽 `IDWriteTextLayout` 哈希缓存。`lighting_semantics_probe --self-test`、`entity_model_probe --self-test`、`entity_interp_view_probe --self-test`、`gate-lint.sh` 全绿。
- [x] **UI-S1** 设置窗口按预览重做（已落地 `settings_panel.cpp` 7 页导航/搜索/深色主题/自绘控件 + 本轮新增 4 项非光照画质选项；`d2d_shell_probe` `886 checks PASS`）
- [x] **UI-S2** 透视默认键统一为 **Q**。更新两处菜单默认提示和快捷键帮助，设置表从实际绑定读取。D2D 工作区实测 Q 切换开关，两套门禁已分段复验。
- [x] **TL-0** 击杀表与比赛统计过滤假死。Upward 的 248 条死亡事件含 2 条假死，时间轴保留 246 条。
- [x] **TL-1** 击杀与死亡分边、关注玩家、击杀悬停和存活条已通过 12-10 所有者画面验收。悬停显示击杀时刻可解析的职业，支持中文与中英混合名。Release 和 577 项 D2D 自检通过。Snakewater 109 条、Upward 246 条记录按顺序逐条与 `player_death` 对齐，核对双方 userid、武器与播放 tick，Upward 的 2 条假死已过滤。窗口冒烟检查的三条音量控件布局失败也出现在改动前的基线。
- [x] **DET-0** 已记录六份钉定录像逐规则命中数及涉及实体槽数，补齐播放器过滤后的结果和越界俯仰读数。见 [12 月 9 日项目状态](PROJECT-STATUS-2026-12-09.md)。
- [x] **DET-1** 检测改造：中断移出、瞬移降提示、急转 180°、连发默认关、全局滑窗资格（`[DA] general_settings.rs:24-26,156-238`）（已于 `feeeb1f2` 落地）
- [x] **TL-2** 异常轨三角+时刻合并+资格过滤（`[DA] review.rs:18-30`）（已于 `feeeb1f2` 落地）
- [x] **播放器中文显示**（12-10 所有者反馈）。HUD 保留 UTF-8 玩家名，工作区玩家列表直接读取录像的原始名称。12-10 Release 实拍确认 `cp_sultry_b8a` 录像中的「皮革warrior」同时显示在画面 HUD 和玩家列表，Snakewater 玩家列表也显示中文；时间轴悬停由 D2D 自检验证中文与中英混合名。
- [x] **本地缺图时禁止播放**（12-10 所有者修订）。按实际 BSP 查找结果拦截，提示“本地没有这张地图，无法播放录像”并显示地图名。Release 验证使用缺图的 Bagel rc13 和本机有图的 Snakewater。
- 所有者侧：~~确认设置预览~~（已通过）；~~选透视键~~（Q）；提供已知干净与已知作弊的录像各几份（DET-1 验收）。
- §29 P-2 已随 SM-5 达标（稳态 `avgFrameMs 7.98 ms` / `p99 10.16 ms` / 主线程 CPU `5.61–5.87 ms`）。
- 首轮检测与帧节奏读数见 [12 月 9 日项目状态](PROJECT-STATUS-2026-12-09.md)。

## 31. 解析器排查：实体包只有 19 个（2026-12-10 11:53 所有者指示）

详情：`docs/reports/PARSER-ENTITY-PACKETS-INVESTIGATION-2026-12-10.md`；独立遍历器 `D:/TF2_Native_Delivery/handoff/tools/demo_walk.py`（照 `[DA] tf-demo-parser` 消息布局）。
结论：尾部 4 字节是 dem_stop（`07`+24 位 tick），网络 tick 与录像 tick 差固定偏移，19 份本地录像全部如此，都不是损坏证据；"只解出 19 个实体包"是解析器问题，19 份本地录像实体包数都约等于帧数。

- [x] **PARSE-0** 定位出错录像的第一个失败消息（已于 `367f29b1` 核查收口）
- [x] **PARSE-1** 修对应读取函数（已于 `367f29b1` 完成并核对）
- [x] **PARSE-2** 历史断档后用实时表重建检查点（`demo_header_entity.cpp`）（已于 `367f29b1` 落地）
- [x] **PARSE-3** 实体包数对照门禁，本机录像全跑（已于 `367f29b1` 完成，`ORACLE-GATE=PASS 9/9`）
- 本节与报告未提交，F 纳入。

## 32. 室内人物/武器偏暗 + 时间轴缩放（2026-12-10 15:12 所有者反馈）

详情：`docs/reports/INDOOR-MODEL-LIGHT-AND-TIMELINE-ZOOM-2026-12-10.md`；预览 `artifacts/ui-design/timeline-zoom-preview-2026-12-10.html`。

- [x] **LIGHT-M1** DA 档模型与武器加 Source 世界光（`persistent.render.modelWorldLights` 与 `worldLights_.modelLights` 已在 `main.cpp`、`native_renderer_entity.cpp`、`native_renderer_frame.cpp`、`native_renderer_viewmodel.cpp` 接入，仅对模型生效；待所有者 DA 档实拍目视验收）。
- [x] **TL-3** 时间轴 PR 式缩放：总览条+亮框、滚轮缩放、平移、预设长度、每 tick 刻度、拖播放头、跟随（已落地 `ui_d2d.cpp`，`d2d_shell_probe` `886 checks PASS`）。
- [x] **TL-3b** 控制条时间与 tick 单击可编辑，Enter 跳转、Esc 取消、越界标红（已落地 `ui_d2d.cpp:3708`，`d2d_shell_probe` `886 checks PASS`）。
- [x] **FS-FREE** 全屏自由视角可移动：空格×2 进、空格回到观察的玩家（已落地 `main.cpp:4430, 5484-5504, 27164`，全屏支持鼠标锁定与 WASD 移动）。
- [x] **I18N** 中英文切换：`[ui] language` + `ui_strings.cpp` 中英双语表 + 设置页实时切换并刷新全部标签/下拉框（已落地并随本轮新增画质选项同步双语）。
- [x] **FS-TL** 删除全屏底部时间轴并改为紧凑悬浮控制条（`layoutUiShellFullscreenBar`），观察玩家血条/名字/弹药已统一为工作区同款（`appendUiShellPlayerVitals`，`25be1fa0`）。
- 清单副本：桌面 `TF2播放器任务清单-光影与时间轴-2026-12-10.md`，handoff 同名文件。
- 本节与报告未提交，F 纳入。

## 33. 饰品穿模：默认帽子/耳机未被隐藏（2026-12-11 13:06 所有者反馈，5975d906）

详情：`docs/reports/COSMETIC-BODYGROUP-CLIPPING-2026-12-11.md`。根因：TF2 服务器不发玩家 m_nBody（`[S] tf_player.cpp:654`），客户端按饰品的 `player_bodygroups` 自己算（`[S] tf_player_shared.cpp:13000-13016`、`econ_entity.cpp:1988-2034`、`animation.cpp:868-884`）；我们只读录像的 m_nBody（`main.cpp:19717-19737`），恒为 0。

- [x] **COS-BG** BG-1 至 BG-4 已落地（`b2e0b643`，`player_bodygroups_probe` `5 assertions passed`；待所有者目视复核）。
- BG-1 至 BG-4 已实现。Release、规则探针和强制清零变异均按预期通过，Metalworks 四职业对照图已抓取，关饰品的 alpha 64161 / beta 26866 与 `5975d906` 逐字节一致。待所有者目视确认和运行中切换饰品复核。
### 2026-12-12 狙击手瞄准与步哨

- 狙击手开镜采用模型自带的站立、移动、蹲伏、蹲移及游泳序列。空中保留跳跃底姿势并叠加瞄准。Upward 实录验证站立与移动开镜，蹲伏、蹲移、游泳和空中仍待实录画面核对。
- 步哨读取录像的分项俯仰与偏航值，用原模型的瞄准层转动炮头；升级使用录像的模型、序列和进度。Upward 验证偏航变化及升级模型取帧。
- Wrangler 红线与护盾错位已修正。红线从动画后的 `laser_origin` 出发，按录像的 `m_hEnemy` 或 `m_hAutoAimTarget` 确定目标，并从对应等级的炮口做地图碰撞检测。原版护盾网格先转为 Source 坐标再随步哨放置，保留录像盾级与阵营。Upward 播放 tick 6200 同机位对照确认护盾包住炮塔、红线指向记录目标。

### 2026-12-13 功能收尾、解析校验与加载性能优化

- 步哨对齐修复（`0cd4b2a9`）已验收。
- 双窗悬停/滚轮/左键切人（`b12c51ae`）、自动模式识别（`KOTH`/`5CP`/`PAYLOAD`）与对应推车进度条/KOTH 双时钟/全屏转播 HUD（`4b56da51`）、异常检测重构与异常轨整合（`DET-1` / `TL-2`，`feeeb1f2`）已先后提交落地。
- 解析断档恢复与实录包校验（`PARSE-0..3`，`367f29b1`）已完成；`ORACLE-GATE=PASS`（9/9 录像 0 失败）。
- 启动至可看首帧加载优化（`3e57b028`）：接入 `PropWatchFlag`/槽位直写缓存、CoW 检查点与 `ArchiveArenaHolder` 异步序列化写盘、`playerTeamClassHistory`、O(1) `BspPakfileIndex`、`prepareMap` 后台预建静态道具/VTF 预解码与碰撞世界、`ModelLoader::buildRenderRequests` 与材质槽解析并行化、`AnimationBindingCache::warm`、启动着色器后台异步预编译及 `resolveArchivedBuildingWorldMatrices` 并发批处理。
- 默认配置实测端到端加载耗时（`tf2_demo_native.exe --quality standard --audio-disabled`）：
  - `cp_snakewater_final1`（64,333 packets）：`firstValidWorldFrame = 7257.5 ms`（总进程 `wallMs = 7959 ms`；同机默认配置优化前 `12,470.7 ms` / 门禁配置基线 `23,935.0 ms`）。
  - `pl_upward_f12`（85,201 packets）：`firstValidWorldFrame = 9507.8 ms`（总进程 `wallMs = 9992 ms`；同机默认配置优化前 `15,342.4 ms` / 门禁配置基线 `37,186.2 ms`）。
- 提交 `3e57b028` 对应代码后实跑门禁与自测全过：`VERIFY-FAST=PASS`（assertions_ok=43, dynamic_brush_rotation=40 checks/0 fail, gate_registry=119）、`ORACLE-GATE=PASS`（9/9 0 fail）、`HISTORY-COVERAGE=PASS`（fixture 4096 <= 2x3565, bagel worst gap 1180 <= 2x761, sampled=512 unavailable=0）、`RESULTS=PASS`（30 OK / 0 FAIL），以及 `entity_message_fixture_probe`（`fixture_failures=0`）、`entity_dormant_probe --self-test`、`demo_open_probe`（motion-continuity / player-audit-review / parser-bounds）、`d2d_shell_probe --self-test`（`SELFTEST=PASS checks=861`）均退出码 0。

### 2026-12-14 任务一/四/五完成与 v0.1.2 阶段停机账目

对照 `tf2_demo_player (2).md`，本轮构建与实测完成情况如下（`.playback` 磁盘数据缓存维持冻结）：

- [x] **任务一（P0，`T1.1–T1.4` 地图动态模型与交互急修，已完成并实测）**：
  - `T1.1`：`ui_d2d.cpp` 时间轴左键单击统一走线性 `X -> tick`，仅双击回合标题或 `Alt+单击` 跳转至 `seg.startTick`（`d2d_shell_probe --self-test` 通过 864 项检查）。
  - `T1.2`：`demo_session.cpp` 扫描默认启用 `entityDormant`；`main.cpp` 动态模型与刷面过滤增加 `entityDormant`、`m_nRenderMode == 10`、`m_nRenderMode != 0 && alpha == 0` 剔除与 `m_nBody` 子模型约束（`entity_dormant_probe --self-test` 252 断言 PASS）。
  - `T1.3`：`demo_header_net.cpp`、`entity_model.cpp`、`entity_transform_track.cpp` 补齐 `m_angRotation[0..2]` 分量读取；修复无 origin 祖先将变换矩阵错重置为单位阵的问题；移除动态 brush 跨门 `bspEntityIndex` 回退绑定，并补读 `dmodel_t::origin`（`bsp_map.cpp`，`entity_interp_view_probe --self-test` 148 断言 PASS；`pl_upward_f12` tick 1500、`gullywash` tick 1497 实测通过）。
  - `T1.4`：动态 brush 顶点改为按图静态 `D3D11_USAGE_IMMUTABLE` VB + GPU 常量缓冲矩阵变换（`worldDynamicBrushVertexSource`），消除 `map_overview.cpp` 等热路径堆分配。
- [x] **任务四（P0，`T4.1–T4.5` ETF2L & AFC 6s/HL 多版本地图与小地图，已完成并实测）**：
  - `T4.1–T4.2`：新增 `MapCatalog`（`map_catalog.h/.cpp`）统一索引 `tf/maps`、`tf/download/maps`、`tf/custom/*/maps`、`steamapps/workshop/content/440` 与 VPK `maps/`，并集成 `parseMapVersion` / `canonicalizeMapFamily` 实现同家族最近版本回退；实测 `koth_bagel_rc13.dem` 自动回退加载 `koth_bagel_rc12.bsp` 并在 UI 显示相近版本提示。
  - `T4.3`：资产检索切换为 `BSP Pakfile -> tf/custom -> tf/download -> TF2 VPK`；`world_material.cpp` 补齐 Pakfile Zip Deflate（方法 8）解压；`bsp_map.cpp` 静态道具解码扩展支持 `StaticPropLump` v4–v11。
  - `T4.4`：`map_basemap.cpp` / `main_hud.cpp` 通用化版本家族小地图键，并在 `map_audit.cpp` 实现基于 `LUMP_MODELS[0]` 与地板网格的正交自动底图兜底。
  - `T4.5`：新增 `--audit-maps-dir` 批测入口：本地实测 `tf/download/maps`（89/89 PASS）与 `tf/maps`（268/268 PASS），共计 357 张 `.bsp` 全数解析成功、静态 Prop 与边界有效。
- [x] **任务五（P0，`T5.1–T5.6` POV Demo 完整播放与 PVS 剔除提示，已完成并实测）**：
  - `T5.1–T5.2`：`SVC_ServerInfo` 读取 `playerSlot` 与 `maxClients` 配合 `userinfo` 校验识别 POV 录制者；打通 `CmdInfo` 相机眼位与 `CTFPlayer::m_hViewModel[0]` 视图模型绑定，修复 `BackToPov` 被 `g_workspaceFollowOverride` 误拒。
  - `T5.3–T5.4`：实现 `EntityPvsSpan` `[enterTick, leaveTick)` 全周期追踪，统一 `isEntityCulledOutOfPvs` 接入 3D 玩家/武器/建筑/弹道、`GameplayFx`、X-Ray 轮廓/头标及 2D `MapOverview` 图标管线。
  - `T5.5–T5.6`：D2D 工作区增加顶部 POV/离视野胶囊提示条、`返回录制者视角 (R)` 按钮、右侧玩家列表 `[视野外]` 徽标及离视野目标相机保持；`demo_tick_audit.cpp` 在 PVS 离场重进时重置运动状态防伪瞬移。实测 `cp_process_f12` 6s POV、`koth_bagel_rc11` 6s POV 与 `pl_upward` HL POV 均成功加载录制者第一人称、`ViewModel` 武器及 PVS 2D 图标剔除。
- [x] **任务二（P0，`T2.1–T2.6` 无缓存 Demo 读取与启动提速，已合入 `8e854623` / `ea5efb50`）**：
  - 完成无缓存扫描热路径优化、两阶段渐进加载与 DXBC 着色器缓存（严格保持 `.playback` 磁盘数据缓存禁用）；`entity_protocol_probe --self-test`（`passed=4 failed=0`）、`demo_open_probe --parser-bounds-selftest` 与 `--motion-continuity-selftest`、`gate-lint.sh` 通过。
- [x] **任务三（P1，`T3.2–T3.4` Engineer 建筑细节补全，已合入 `3d968f7c`）**：
  - 补全 `m_bBuilding`/`m_flPercentageConstructed` 展开、1/2/3 级升级序列切换插值重置、`SND_STOP` 按位检测与实时空间坐标跟踪，及 `object_destroyed` 确定性 3D 碎片模拟；`entity_model_probe --self-test`、`audio_scheduler_probe --self-test`（42/42 检查、11/11 变异全捕获）、`gate-lint.sh` 通过。

### 2026-12-15 v0.1.3 P0 急修批量落地（`task/merge-all`）

- [x] **`T6.1 / T6.2 / T6.16 / T6.17`（已合入 `bacec2ce`、`9763aee4`）**：
  - `T6.1`：STV 录像禁用客户端 POV PVS 剔除语义，消除全员误标 `[视野外]`。
  - `T6.2`：第一人称 `CTFViewModel` 接入 `m_nSkin` 与队伍皮肤族解析（BLU 工具箱/机械手/手臂皮肤同步）。
  - `T6.16 / T6.17`：工作区自由视角 FPS 鼠标锁定（按住 `Alt` 释放指针）与播放状态恢复修复。
- [x] **`T6.8` 小地图标题安全栏与非方形世界投影对齐（已实现并自测通过）**：
  - `map_audit.cpp` / `map_overview.cpp`：自动底图纹理按世界宽高比输出；居中大地图模式（`centered == true`）顶部预留 `22px` 标题安全栏（绘制当前地图名并下移 `panel.mapY`、等量缩减 `panel.mapSide`），保留非居中 `250x250` 模式几何布局；玩家图标按 `textureX/Y/W/H` 投影裁剪并与 `LEGACY MAP` 角标对齐。
  - `d2d_shell_probe.cpp`：新增 `checkMinimapProjection()` 纳入 `--self-test`，验证 `1024x512` 非方形世界边界下 `2:1` 宽高比保持、越界标点裁剪、合法玩家标点均落于 `[textureX, textureX + textureW] × [textureY, textureY + textureH]` 且顶部标题不越界。
- [x] **`T6.13` Demoman 榴弹/粘弹发射器第三人称换弹动作（已实现并过门禁）**：
  - `main.cpp`：修正 `models/player/demo.mdl` 槽位与序列绑定，`CTFGrenadeLauncher` / `CTFCannon` 路由至 `secondary` 槽（`SECONDARY_reload` / `SECONDARY_reload_loop` / `a_SECONDARY_reload_end` 及蹲姿/游泳变体），`CTFPipebombLauncher` 路由至 `primary` 槽（`PRIMARY_reload` / `a_PRIMARY_reload_loop` / `a_PRIMARY_reload_end` 及蹲姿/游泳变体）；接入武器实体 `m_iReloadMode`（`1`/`2`/`3`）、`m_bInReload` 与 `m_iClip1` 增量兜底驱动循环换弹手势。
- [x] **`T6.15` Heavy 机枪预热（Spin-up / Deployed）与第三人称枪管旋转（已实现并过门禁）**：
  - `gameplay_effects.h` / `animation_gesture.h` / `main.cpp`：新增 `kFxCondAiming = 0`，将 `GestureContext::deployed()` 扩展至 `CTFMinigun`；为 `models/player/heavy.mdl` 绑定 `stand_deployed_PRIMARY` / `PRIMARY_deployed_movement` / `crouch_deployed_PRIMARY` / `PRIMARY_swim_deployed_movement` 与瞄准矩阵 `PRIMARY_aimmatrix_deployed` / `_crouch` / `_swim_deployed`；接入 `spoolup` / `spooldown` 手势与第三人称机枪 `barrel` 骨骼角速度旋转。
- [x] **`T6.3` Engineer / Gunslinger 第一人称 Bonemerge、断手与切模型保护（已实现并过门禁）**：
  - `model_loader.h/.cpp` / `viewmodel.h/.cpp` / `main_viewmodel.h/.cpp` / `main.cpp`：在 `ModelMeshData::Range` 保留 `(bodyPart, model)` 并传递 `bodyParts`，按 `m_nBody` 过滤隐藏子模型 range；检测 `CTFRobotArm` / `itemDefIndex == 142` / `gunslinger` 时将 `c_engineer_arms.mdl` 的 `rightarm` bodygroup 置 `1` 隐藏手套；放开第一人称 `c_model` 同名骨骼合并；监听 `CTFViewModel::m_nModelIndex` 与路径切换，切换首帧或 `sequence >= numlocalseq` 时重置 `cycle = 0` 并回退 `draw`/`idle` 序列。
- [x] **`T6.4` Upward 卷帘门穿屋顶（已合入 `907ed11b`）**：
  - `entity_model.cpp` / `main.cpp` / `entity_interp_view_probe.cpp`：`resolveEntityWorldMatrix` 补齐父链 `m_fEffects & kEffectNoDraw(0x20)` 隐藏检测与无 `m_vecOrigin` 纯旋转祖先的 DB-1 Class A 语义；`matrix[11] -= 0.1f` 移出父链循环，避免多级父链重复叠加单帧 Z 偏置；`mapNetworkEntities` 增加 `entityDormantShouldDraw` 与父链 `parentDormant` 休眠过滤，防止 STV 录像下休眠门体/父节点残留绘制；`entity_interp_view_probe.cpp` 新增 `testMoveParentWorldMatrix()`，父子级联 Z 偏移断言更新为单次 `-0.1f`（`composed[11] = 302.9f`）。
  - 自测：`entity_model_probe --self-test` 与 `entity_interp_view_probe --self-test`（152 assertions）均通过；持锁 `verify-fast.sh` 通过（`VERIFY-FAST=PASS`，`assertions_ok=43`）。
- [x] **`T6.5` 地图指示牌/墙面贴花 Z-Fighting 乱纹（已实现并过门禁）**：
  - `vmt_material.h/.cpp` / `native_renderer.h` / `main.cpp` / `native_renderer.cpp` / `native_renderer_world.cpp` / `native_renderer_frame.cpp`：补齐 VMT `$decal` 解析并透传至 `WorldTexture`；扩展 `WorldDrawBatch` 子批次为三档（`0=opaque`、`1=blended`、`2=decal`），同步更新 `setWorldVisDrawList` 与 `sky3dBatchForTriangle` 索引映射；创建贴花专用正向深度偏置光栅化状态（`DepthBias = -4`、`SlopeScaledDepthBias = -1.5f`、`DepthBiasClamp = -0.001f`）与禁写深度状态（`DepthWriteMask = ZERO`、`DepthFunc = LESS_EQUAL`），在不透明与混合世界几何之后独立绘制并恢复状态。
- [x] **`T6.6` `cp_gullywash_final1` 位移地面发黑与材质混合硬切（已实现并过门禁）**：
  - `bsp_map.cpp`：将 `dDispVert::alpha`（`0..255`）按 `alpha / 255.0f` 归一化至 `[0, 1]`（`cp_gullywash_final1` 实测不同权重数由 `4` 恢复至 `254`，消除位移三角对角线硬切）。
  - `vmt_material.cpp` / `terrain_blend_probe.cpp`：在 `resolveNode()` 补齐 `Patch` VMT `"insert"` 块标量合并，并为 `terrain_blend_probe` 接入 `IncludeReader`。
  - `native_renderer_world.cpp`：当 `WorldVertexTransition` 材质的 `$basetexture2` 未命中或禁用时强制将顶点 `blend` 置 `-1.0f` 并关闭 `blendModulate`，回退单层 `$basetexture` 避免采样空/黑图块。
- **版本**：`VERSION.txt` 由 `0.1.2/102` 升为 `0.1.3/103`（v0.1.3 首版包标识）。
- **验证证据**：持锁运行 `verify-fast.sh`（`VERIFY-FAST=PASS`，`assertions_ok=43`，`dynamic_brush_rotation=40 checks/0 fail`，`gate_registry=119`）、`terrain_blend_probe.exe`（`--refusal-fixtures` 8/8 + 2 对照通过，`cp_gullywash_final1` `disp.distinctWeights=254`、`alphaPairingDetached=0`）、`d2d_shell_probe.exe --self-test`（`SELFTEST=PASS checks=872`）与 `tools/warn-check.sh`（`WARN-GATE=PASS new=0 fixed=0 same=0`）。
- [x] **`T6.7` `koth_clearcut` 铁门/电锯/弹药盒异常（已实现并过门禁）**：
  - `demo_header.h` / `demo_header_entity.cpp`：新增 `entitySerialByIndex`（10-bit serial，`0xffff` 未置位），在 `EnterPVS` 槽位复用或 `classId` 变更时清理旧 `entityStates`、变换/休眠/属性缓存与 CoW 脏标记，在 `LeavePVS`/`Delete` 时复位 serial。
  - `bsp_map.h/.cpp` / `main.cpp`：`BspDynamicBrushModel` 补齐 lump 0 `angles` 解析（`entityAngles`/`hasEntityAngles`）；无父链且 `composeDynamicBrushPose` 返回 `no-origin` 的动态笔刷回退至 BSP lump 0 `entityOrigin`/`entityAngles`（或 `dmodelOrigin`）；`composeDynamicBrushPose` 与 `resolveEntityWorldMatrix` 对既无 `origin` 又无 `angles` 的未初始化祖先节点 fail-closed，保留纯旋转祖先（`hasAngles`）DB-1 Class A 语义。
  - `entity_model.cpp` / `main.cpp` / `entity_interp_view_probe.cpp`：`EntityModelResolver::buildInstances` 与主渲染路径补齐 `classId < 0`、`EF_NODRAW`（`0x20`）与 `kRenderNone`（`10`）隐藏剔除，以及 `moveparent`/`m_hMoveParent` 父链世界矩阵（含纯世界 `parentMatrix[11]` 无重复 `+0.1f` Z 偏置）与欧拉角解析；`entity_interp_view_probe.cpp` 新增 `T6.7` 未初始化父节点 fail-closed 与 `testT67BuildInstancesGuards()` 断言。
  - **验证证据**：持锁运行 `verify-fast.sh`（`VERIFY-FAST=PASS`，`assertions_ok=43`，`dynamic_brush_rotation=40 checks/0 fail`，`gate_registry=119`）、`entity_interp_view_probe.exe --self-test`（`SELF-TEST OK: 157 assertions`）、`tools/gate-lint.sh`（`GATE-LINT=PASS findings=0`）与 `tools/warn-check.sh`（`WARN-GATE=PASS new=0 fixed=0 same=0`，`tus=220`）。
- [x] **`T6.9` 天空盒穿模 / 海面闪烁（`pl_upward` 3D Skybox 与海面修复，已实现并过门禁）**：
  - `main.cpp`：记录 `sky3dVisibleFaces` 并在构建前景 `worldWaterVertexBuffer_` 时跳过属于 3D 天空盒（`sky3dFaces`）的水面三角形，防止 `pl_upward_f12` 等地图位于 `sky_camera` 区域的海面（85 faces / 170 triangles）被未缩放地重复绘制在前景主世界 `viewport` `[0, 0.875]` 中穿模。
  - `native_renderer_frame.cpp`：`drawWorldSkyGeometry3d` 由 `worldSkyRasterizerState_`（`D3D11_CULL_NONE`）切换为 `worldBackfaceCull_ ? rasterizerState_ : worldNoCullRasterizerState_`，恢复 3D 天空盒笔刷背面剔除；在 `reserveSkyDepth` 激活时移除 `sky3dConstants.mvp` 多余的 `1/64` NDC 深度压缩，恢复 `skyViewport` `[0.875, 1.0]` 全段 64 倍深度精度以消除远景海面与山体 Z-fighting 闪烁。
  - `world-sky3d-check.sh`：按 D-42 规范补齐 `--window-size 1280x720 --quality standard` 与每轮清理旧 `.ini`，消除未设质量档位导致的 `D-95` 1-LSB 抖动。
  - **验证证据**：持锁运行 `world-sky3d-check.sh`（`WORLD-SKY3D=PASS`，`pl_upward_f12` `default.bmp == on.bmp` 逐字节一致，`sky3d` 1701 tris，前景 `worldWater` `faces=0`）、`verify-fast.sh`（`VERIFY-FAST=PASS`，`assertions_ok=43`，`dynamic_brush_rotation=40 checks/0 fail`，`gate_registry=119`）、`tools/gate-lint.sh`（`GATE-LINT=PASS findings=0`）与 `tools/warn-check.sh`（`WARN-GATE=PASS new=0 fixed=0 same=0`，`tus=220`）。
- [x] **`T6.10` 铁丝网缺失（世界笔刷 `$nocull 1` 透传，已实现并过门禁）**：
  - `native_renderer.h` / `native_renderer_world.cpp` / `native_renderer_frame.cpp` / `main.cpp`：将 VMT `material.noCull` 透传至 `WorldTexture` 与 `WorldDrawBatch`，世界子批次由 3 档扩展为 6 档（`subMode = alphaMode * 2 + (noCull ? 1 : 0)`），同步更新 `setWorldVisDrawList` 与 `sky3dBatchForTriangle`；`drawWorld` 在 `alphaMode == 0/1` 时按 `batch.noCull || !worldBackfaceCull_` 切换 `worldNoCullRasterizerState_`，并在世界批次循环结束后无条件恢复光栅化状态。
- [x] **`T6.11` POV 静态地图物体防剔除（已实现并过门禁）**：
  - `entity_dormant.h/.cpp` / `main.cpp`：新增 `isStaticMapObjectClass`，在 POV 模式下豁免 `worldDynamicBrushModels` 与 `mapNetworkEntities` 中静态地图实体（`CDynamicProp`、`CPhysicsProp*`、`CFunc*`、`CBaseDoor` 等）的 PVS/dormant 剔除及 `parentDormant` 链拦截，不改变 STV `T6.1` 与 POV 玩家/建筑/抛射物 PVS 剔除语义。
  - **实机验证**：`autorecord_2026-06-16_21-42-44.dem` tick 5000 实测全图跨 PVS 静态门体/控制点底座/道具（`x=-3533` 至 `+3469`）均保留绘制。
- [x] **`T6.12` 非录制者合成 ViewModel（已实现并过门禁）**：
  - `entity_model.h/.cpp` / `main.cpp` / `entity_model_probe.cpp`：新增 `classFirstPersonArmsModelPath`、`synthesizeViewModelForPlayer`（返回 `ViewModelEntityLookup`）与 `findPlayerActiveWeaponBodyInput`，在 POV/STV 观察非录制者且无 `CTFViewModel` 实体时依据 `m_iClass` 与 `m_hActiveWeapon -> m_iWorldModelIndex` 合成第一人称手臂与武器模型，保留 `T6.2` 皮肤族回退与 `T6.3` Gunslinger/切枪保护；补齐 STV `--first-person on` 截图路径 `stvFirstPersonCapture` 判定，`entity_model_probe.cpp` 新增合成手臂+武器单测。
  - **实机验证**：`pl_upward_f12.dem` tick 5000 `--first-person on` 实测第一人称手臂与武器正常绘制（`drawn=39`、`boneTableCoverage=68/68`）。
- [x] **`T6.14` POV 他人饰品缺失（已实现并过门禁）**：
  - `wearable_instance.h/.cpp` / `main.cpp`：新增 `WearableTableRequest::allowOwnerGenerationChange`，仅在 POV 模式下允许因宿主玩家进出 PVS 导致的 `ownerGenerationAtEnd > ownerGeneration`，保留 `deleted-and-reused-slot` 默认拒检语义。
  - **实机验证**：`autorecord_2026-06-16_21-42-44.dem` tick 5000 `scene: cosmetics` 由 `examined=32 renderable=1 drawn=1` 恢复为 `examined=32 renderable=20 worldRenderable=19 drawn=3 poseUnavailable=0 bonesMerged=9`。
  - **汇总门禁证据（`T6.10 / T6.11 / T6.12 / T6.14`）**：持锁运行 `verify-fast.sh`（`VERIFY-FAST=PASS`，`assertions_ok=43`，`dynamic_brush_rotation=40 checks/0 fail`，`gate_registry=119`）、`entity_interp_view_probe.exe --self-test`（157 assertions）、`entity_dormant_probe.exe --self-test`（252 assertions）、`tools/gate-lint.sh`（`GATE-LINT=PASS findings=0`）与 `tools/warn-check.sh`（`WARN-GATE=PASS new=0 fixed=0 same=0`，`tus=220`）。

### 2026-12-16 v0.1.3 第二批 P1（`T7–T10`，已合入 `task/merge-all`）

- [x] **`T7.1–T7.5` 击杀播报 / VPK 图标 / 转播 HUD**（5 项，P1；已合入 `d9d58727` / `ae54548c`）：`mod_textures_probe`（`passed=23 failed=0`，real-tf2 `entries=298 atlas=1024x64 vtfs=4 slots=14`）、`d2d_shell_probe --self-test`、`hud_probe`（`failures=0`）、`gate-lint.sh` 通过。
- [x] **`T8.1–T8.5` Pyro 火焰 / Crit / 飞行物轨迹**（5 项，P1；已合入 `5b25ab3f` / `ee4d564d`）：Pyro 火焰与灼烧暗角、Crit/Mini-Crit Fresnel 与弹道、Catmull-Rom 轨迹丝带（`shaderJobs[22]`）；`temp_effect_probe --gameplay-fx`（`status=pass`）、`projectile_track_probe --self-test`（`all assertions held`）、`gate-lint.sh` 通过。
- [x] **`T9.1–T9.5` 异常帧检测去噪 / 规则矩阵 / 复查**（5 项，P1；已合入 `2d7505ca` / `6823a6b3`）：`AuditContextGuard` 白名单、6 类反作弊矩阵、置信度评分与复查工作流；`demo_open_probe --player-audit-review-selftest`（`PLAYER-AUDIT-REVIEW=PASS` + `T9-SYNTHETIC-SUITE=PASS`）通过。
- [x] **`T10.1–T10.4` logs.tf 准度统计**（4 项，P1；已合入 `adc6a39c` / `2fea2034`）：按玩家 × 职业 × 武器准度统计与 D2D 面板；`demo_open_probe --accuracy-stats`（`checks=21 failed=0`）、`gate-lint.sh` 通过。

### 2026-12-16 所有者实机反馈跟进（`pl_upward_f12` 截图核验）

- [x] **击杀播报武器图标高对比度修复**：修正 `mod_textures.cpp` 中 `dfile`（亮色图标用于深色卡片）与 `dnegfile`（暗色反相图标用于浅色高亮卡片）的明暗反转，并增强深色卡片亮白度与浅色卡片深炭黑对比度；`mod_textures_probe` 新增亮/暗卡像素亮度断言。
- [x] **`pl_upward_f12` 卷帘门仍有异常**（已修复，待实机复验）：修正 `main.cpp` `composeDynamicBrushPose` 中 `local[12]` 缺失中间行 `{0,1,0,0}` 导致无旋转动态笔刷塌缩的矩阵 bug，并在 `mapNetworkDraws` 骨骼动画循环放行 `door_slide` / `_dynamic.mdl`（含 13 骨 3 序列 `door_slide_large_dynamic.mdl`）驱动 `m_nSequence`/`m_flCycle` 卷帘开合动画。
- [x] **`pl_upward_f12` 铁丝网仍有异常**（已修复，待实机复验）：`native_renderer_shaders.cpp` 对世界图集 `$alphatest` 镂空材质（`featureMask & 16u`，含 `METAL/CHICKEN_WIRE001`）改用 `SampleLevel(..., 0.0)` 采样 mip 0，消除远距离/掠射角 mipmap alpha 均值超过 `0.25` 导致的实心黑块与相邻图块渗色。
- [x] **步哨枪（Sentry）发射火箭方向朝向不对**（已修复，待实机复验）：`demo_header_entity.cpp` `captureProjectileModels` 对 `CTFProjectile_SentryRocket`/`CTFProjectile_Rocket` 优先依据 `m_vInitialVelocity`/`m_vecVelocity` 计算 Source 俯仰/偏航角覆盖旋转矩阵；`main.cpp` 渲染插值兜底校验实际轨迹位移向量与弹体 `+X` 前向夹角（`dot < 0.85` 时按轨迹对齐）。
- [x] **Heavy 第三人称拳头错位**（已修复，待实机复验）：`main.cpp` 两处 `wearableBindings` 采集扩展覆盖 `bip_hand_L/R`、`bip_lowerArm_L/R`、`weapon_bone_L` 骨骼武器，并在手持武器骨骼合并路径纳入 `CTFFists`（`merge.mergedBones > 0`），避免双手拳套回落至单骨刚性 `weapon_bone`。
- [x] **全屏正在观察玩家 UI（血条 / 名字 / 子弹数）与工作区统一**（已修复，待实机复验）：`main_hud.cpp` 全屏覆盖层改为调用与工作区一致的 `appendUiShellPlayerVitals(fsOverlay.shapes, viewport, target, observedName)`，统一血量、居中玩家名与弹药布局样式。
- [x] **设置面板新增非光照画质选项（默认零性能开销）**：设置页「画面」新增 4 项下拉选项并实时写盘生效——抗锯齿倍率 MSAA（关闭 / 2x / 4x / 8x，支持运行时重建 MSAA 渲染目标与光栅化状态，关闭时零 MSAA 开销）、材质分辨率 `textureAtlasMax`（128 / 512 / 1024，重进地图生效）、材质清晰度 `textureMipBias`（0 / 1 / 2 / 3，热更新采样器）、各向异性过滤 `anisotropicLevel`（关闭 1x / 2x / 4x / 8x / 16x，热更新采样器）；均使用 `*Given` 守卫保证未改动配置零回归。
- [ ] **设置面板新增光照开关选项**：各类光照开关按所有者指示暂留，后续排期。

### 2026-12-16 下一阶段优化与功能升级清单（v0.1.4 已完成，按 A→F 顺序收口）

#### A. 鉴挂系统（异常帧检测）全面升级与降误判
- [x] **DET-2 鉴挂检测引擎全面升级（大幅降低误判）**（已提交 `b4b6827f`）：扩大 `AuditContextGuard` 保护窗（6→10 ticks），新增 `teamplay_round_win`/`stalemate` 与状态保护（`kCondTaunting`/`kCondStunned`/`kCondTeleported`/`kCondBlastJumping`），修复 `spinOscCount` 缺失复位分支，收紧 Triggerbot（`TE_FireBullets` 命中扫描 + 1.6° 锥角 + 静态准星过滤 + 2400-tick 聚合窗）、SilentAim（抑制孤立 1-tick 抖动）与 AimLock（>=6° 角扫掠 + 交叉佐证），新增 4 组负控测试；验证：`demo_open_probe --player-audit-review-selftest` → `PLAYER-AUDIT-REVIEW=PASS`、`T9-SYNTHETIC-SUITE=PASS yawWrap=2 negAnom=0 silentAim=1 aimLock=1 triggerbot=1 bhop=1 wall=1 review=1`。

#### B. 玩家饰品开关 & 特殊武器变体正确显示（一/三人称同步）
- [x] **COS-1 设置面板新增「玩家饰品」开关（关闭时还原原版兵种默认饰品）**（已提交 `54a96683`）：工作区设置“显示”页新增 `kWorkspaceCosmetics` 开关并持久化；关闭时隐藏全部玩家饰品实体并强制 `draw.body = 0u` 还原原版兵种默认头饰/bodygroup，同时保留活动武器自带 bodygroup（如 Gunslinger）。
- [x] **WEP-1 节日武器 / 机器人头（Botkiller）/ 澳元素（Australium）武器正确显示（第一人称 & 第三人称同步）**（已提交 `54a96683`）：扩展 `ItemSchema`（`extraWearable`/`extraWearableVm`/`skinRed`/`skinBlu`/`isAustralium` + prefab 继承 + `weaponExtras`），将 `kViewModelSkinFamilyVariants` 从 2 扩至 16 并新增 `uploadViewModelAttachmentMesh`/`setViewModelAttachmentState`，1P ViewModel 与 3P WorldModel 同步支持节日彩灯（attr `2053`）、Botkiller 机器人头挂件（skin 0–11）与澳元素/金平底锅（attr `2027` / skin `8` / `1071`）；验证：`d2d_shell_probe --self-test`（`checks=887`）、`entity_model_probe --self-test` 全通过。

#### C. Demo 解析提速（目标压至 4 秒以内；基线 `45process.dem` 81 MB 实测 `13.93 s`）
- [x] **PARSE-1 扫描期实体属性改用扁平 `propIndex` 数组 + 全局 COW Checkpoint**（已提交 `b4265800`）：在 `demo_header.h` / `demo_header_entity.cpp` 引入 `FlatEntityProp`/`FlatEntityState`（紧凑 `(propIndex, value)` 向量 + 每类共享 `flatPropNames`）并启用全局 COW checkpoint，消除扫描期百万级哈希表深拷贝；实测 `45process.dem`（81 MB / 120,931 包）全量解析由 `13,926 ms` 降至 **`3,072 ms`（3.07 s，4.5× 提速，达标 < 4 s）**，`entity_failures=0`，`entity_dormant_probe --self-test` 252 项断言全通过。
- [ ] **PARSE-2 / PARSE-3 后续可选深化**：当前 `PARSE-1` 已将全量解析压至 `3.07 s`（提前达成 `< 4 s` 目标）；`SendTable` 预编译槽位表与渐进加载解耦留作后续 v0.1.5 进一步冲刺 `< 1.5 s` 时推进。

#### D. 第一人称 & 第三人称动作补完与衔接优化
- [x] **ANIM-1 + ANIM-2 第一/三人称动作补完与衔接优化**（已提交 `e03e8df5`）：`viewmodel.h/.cpp` 与 `main.cpp` 为第一人称 ViewModel 接入 `AnimationSequenceTransition` 骨骼级交叉淡化；`animation_binding.cpp` 切枪过渡保留下半身步态（即使 MDL `fadeIn==0` 也提供 `0.14 s` 兜底）、非 snap 零淡入序列补 `0.07 s` 过渡、限制 `outgoing` 上限 3 项并复用 `thread_local LocalPose`。

#### E. 运行时性能进一步加强
- [x] **PERF-1 D2D 静态面板离屏位图缓存**（已提交 `bbdbe883`）：`ui_d2d.cpp` 新增 `workspaceCacheBitmap` 离屏缓存（30 Hz 刷新或任意交互/状态变更即时脏重绘，中间帧单次 `DrawBitmap` 复用）；实测 `uiD2dMs` 由 `2.05 ms` 降至 `1.55 ms`，`d2d_shell_probe --self-test` 887 项全通过。
- [x] **PERF-2 远距非观战玩家错帧骨骼动画求值**（已提交 `dcb95829`）：在 `PlayerAnimationRuntime` 缓存 `AnimationSampleResult`，非诊断回放态下对距离相机 >1600 HU 的远距 3P 玩家按 `(tick + entityIndex) & 1` 错帧复用姿态，降低多人团战动画求值开销。

#### F. UI 与交互设计优化
- [x] **UI-UX-1 + UI-UX-2 复查快捷键、速查浮层、实时性能条与音量对齐**（已提交 `dcb95829`）：`main.cpp` 新增 `[` / `]` 快捷键前后跳转异常帧（与 `PgUp`/`PgDn` 并行）；`ui_d2d.cpp` 新增 `H` / `?` 呼出、`Esc` 关闭的快捷键速查浮层；`settings_panel.cpp` 画质页新增实时 `FPS / ms` 性能状态条，并统一主音量/命中反馈音量输入框 `WS_EX_CLIENTEDGE | ES_RIGHT` 样式对齐；验证：`bash tools/gate-lint.sh` → `GATE-LINT=PASS findings=0 files=202`。

### 2026-12-16 v0.1.4.1 稳定性与卡顿热修（针对桌面实测闪退 / 切换饰品卡顿 / 归档变慢）
- [x] **HOTFIX-1 修复 `0xc0000005`（`memcpy` RVA `0x4ad9db`）闪退与归档/缓存回退**：移除 `demo_header.h` / `demo_header_entity.cpp` 中引用悬空属性指针且绕过 `slotBlobCache` / `demo_playback_cache` 的 `FlatEntityState`，改为安全全局 COW `sharedStates`（仅复制脏槽位、100% 复用 `slotBlobCache` 与回放缓存，`entity_failures=0`，`entity_dormant_probe --self-test` 全通过）。
- [x] **HOTFIX-2 消除鼠标移动与切换饰品时的 UI 双重重绘卡顿**：移除 `ui_d2d.cpp` 中每次 `WM_MOUSEMOVE` 触发双通道离屏重绘的 `workspaceCacheBitmap`，恢复轻量单通道绘制（保留 `H`/`?` 快捷键速查浮层）；`main.cpp` 菜单栏 `kMenuFxCosmetics` 同步更新持久化设置，并确保桌面 `settings.ini` 默认 `cosmetics=1`（开启饰品）。
- [x] **HOTFIX-3 武器多皮肤 VTF 解码/上传去重 & `PERF-2` 零拷贝复用**：`native_renderer_entity.cpp` 增加 `skinFamily != 0 -> 0` 材质回退，`main.cpp` 附着加载线程与初始加载跳过与 `family 0` VTF 完全相同的皮肤变体（保留澳元素/Botkiller 独立皮肤，消除高达 16x 冗余 VTF 解码与 GPU 纹理上传）；`PERF-2` 错帧缓存改为 `const auto&` 零拷贝引用。实测 `45process.dem` 帧节奏 `uploadMs` 由 `2.343 ms` 降至 `1.719 ms`，`cpuSum` 由 `2.99 ms` 降至 `2.49 ms`，`p95FrameMs=9.94 ms`，零闪退；`gate-lint.sh` `PASS findings=0`。
- [x] **HOTFIX-4 根治播放 <1 分钟 `0xc0000005`（`memcpy` RVA `0x4acdbb`）闪退与天空盒红蓝异常物体**：通过分析 Windows CrashDump (`tf2_demo_native.exe.42620.dmp` 及全部历史转储) 定位到 `native_renderer_overlay.cpp::setProjectileTrackPoints` 创建/拷贝 `std::vector<TrajectoryRibbonVertex>`（56 字节/顶点）时误用了 `sizeof(WorldVertex)`（远大于 56 字节），且 `native_renderer_frame.cpp` 绘制弹道丝带时 `trackStride` 也误传 `sizeof(WorldVertex)`——导致顶点步幅错位将红/蓝阵营弹道拉成巨型碎片射向天空盒，并在弹道顶点数增多时 `memcpy` 越界读穿虚拟内存页触发 `0xc0000005`。三处统一修正为 `sizeof(TrajectoryRibbonVertex)` 并通过全部探针与连续回放压测。

### 2026-12-16 v0.1.5 性能、特效、视角/动画与 logs.tf 数据面板收口

| 编号 | 任务项 | 提交 SHA | 实测结果 |
|---|---|---|---|
| V15-1 | 内存瘦身（1.2 GB → ~600 MB）：释放扫描缓存/纹理查询表、默认模型 VTF 512 上限、K32EmptyWorkingSet | `c3e51349` | Working Set `1,223 MB → 327–377 MB`，Private Commit `-1.41 GB` |
| V15-2 | 工作区导播 HUD 交互 & 删除底中重复观察卡片：左右 BLU/RED 血条点击切视角；移除图二底中卡片 | `b177d5e4` | `hudBroadcastHitTestPlayer` 点击切视角；`showObservedCard=false` 移除重复卡 |
| V15-3 | 火箭/粘弹/榴弹红蓝球形爆炸特效（`~0.38s` 快现渐隐双层球体） | `b177d5e4` | `CTETFExplosion`/`CTEExplosion` 按发射者/弹道队伍区分红蓝渐变球体 |
| V15-4 | 修复士兵第一人称莫名其妙瞬移（插值 `hold` 覆写活快照 + `playerSpeedLimit=3600`） | `da1884c7` | 仅 `lerp` 写入插值位姿，`hold` 保留原快照；火箭跳高速不回弹瞬移 |
| V15-5 | 补全 Demoman 及全兵种第三人称开火动画（按 `weaponPoseFamily` 匹配 + Pyro 气爆） | `da1884c7` | 全 9 兵种主/副/近战/PDA/ITEM 开火与下蹲开火序列补齐 |
| V15-6 | 对局数据面板对齐 `logs.tf` + 士兵火箭筒/Demoman 榴弹与粘弹准度 | `a5a88665` | 新增 `BS`/`HR`/`Ubers`/`Drops` 与医生统计表；火箭/榴弹/粘弹独立统计命中率 |
