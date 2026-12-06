# TF2 Demo Player Native 完整交接清单 · 2026-12-05

## 1. 项目总览

Windows 原生 TF2 Demo 播放与复盘工具。使用 C++、D3D11 与 D2D，从本机 TF2 安装读取地图、模型、材质和声音，解析 POV 与 STV 录像，并提供第一人称、第三人称、自由视角、时间轴、异常扫描和逐条复查。交付目标是画面、动作和声音尽量忠实于 TF2，拖动进度和倒退跳转可复现，低配机可长时间使用。

主流程为 `DemoSession → 录像索引和协议解码 → 实体、相机、事件与动作时间线 → 当前 tick 的姿态、声音与场景 → D3D11/D2D 工作区`。重点入口是 `native/src/demo_session.cpp`、`demo_header*.cpp`、`main.cpp`、`native_renderer_*.cpp`、`main_hud.cpp` 与 `ui_d2d.cpp`。历史里程碑见 [项目现状](../PROJECT-STATUS-2026-12-04.md)、[原总任务清单](MASTER-TASKLIST.md) 和 [11-23 交接](../HANDOFF-2026-11-23.md)，其中的构建和发布结论以各自 SHA 为准。

## 2. 接手基线

| 项目 | 状态 |
|---|---|
| 开发工作树 | `D:/TF2_Native_Worktrees/t117-merge`，分支 `task/merge-all`，HEAD `498cb162`。该提交修复了从 D2D 启动器打开录像时丢失功能开关的问题 |
| 本轮代码提交 | `37514d25` 第一人称、开镜和地图摆放，`02581ef2` Spy 副手与动画缓存，`bf583bd3` VPK 共享及地图可见性内存优化，`0f4a0229` 音频声道更新回退；**2026-12-06 收口提交**：`908f99a5` 榴弹弹巢与门禁、`6d11508c` 榴弹/Spy 报告同步、`004d2d59` `--viewmodel-offhand` 门禁与 `C4244` 清零、`85c9fe61` 投射物 0.2s/0.1s 隐藏与轴向/插值、`a9d69de8` ViewModel parity/`EF_NODRAW` 与 P1 音量持久化/全屏自由视角 |
| 工作树 | 12-06 定向验收后的音频与主窗格追尾修复、探针及文档更新尚未提交。原有未跟踪资料仍在 |
| 产品与探针 | 本轮定向构建使用 `native/build-nmake/`，产品 `tf2_demo_native.exe`，音频探针 `sound_timeline_census_probe.exe`、`audio_effects_probe.exe` |
| 录像 | `E:/demo测试/koth_bagel_rc11/POV/testdemo111.dem`，SHA-256 `19554a89b8a0d1a7671a1e6fa79ed44c632a5477496e7225ded04dac7032360c` |
| TF 资源 | `D:/SteamLibrary/steamapps/common/Team Fortress 2/tf` |
| 本地证据 | 本轮 `.scratch/accept-dec06/`，历史截图与测量 `.scratch/t117-switch-regression-e29YK1/` |
| 发布 | 桌面 `TF2-Demo-Player-Portable-2026-12-06-RC2.zip` 已重打，解包 14 个文件哈希一致。构建基于本地 `498cb162` 和当前未提交源码，实际身份见包内 sidecar。 [打包日志](../../.scratch/launcher-inline/package.log) |
| 验收范围 | 产品与探针定向构建、样本录像实拍、模型加载与回退对照通过。全量 `verify-all`、`verify-release`、第二台机器和全职业矩阵未在本提交验收 |

## 3. 参考代码库与资料

| 优先级 | 参考 | 用法 |
|---|---|---|
| 1 | [OthmanAba/TeamFortress2](https://github.com/OthmanAba/TeamFortress2) | 按所有者要求优先对照。本地 `D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src`，检出的参考版本 `1b81dde`。重点查 TF2 武器、Spy、相机、协议、材质和音频 |
| 2 | [ValveSoftware/source-sdk-2013](https://github.com/ValveSoftware/source-sdk-2013) | 官方 SDK，交叉核对姿态混合、骨骼、实体、镜头、材质和声音语义 |
| 3 | [ValveSoftware/Source-1-Games](https://github.com/ValveSoftware/Source-1-Games)、[pmrowla/hl2sdk-csgo](https://github.com/pmrowla/hl2sdk-csgo) | 补充 Source 工程资料与跨分支对照，涉及 TF2 版本差异时回到主参考与实际录像 |
| 4 | [elo6371/tf2-native-dev](https://github.com/elo6371/tf2-native-dev)、[elo6371/tf2-demo-player-native](https://github.com/elo6371/tf2-demo-player-native) | 本项目开发主库与公开导出仓，修改和门禁以本地开发分支为准 |
| 5 | [bryjch/dribble.tf](https://github.com/bryjch/dribble.tf)、历史清单中的 demoscope、[本机 TF2 Demo Analyser build 4](<C:/Users/Administrator/Downloads/TF2-Demo-Analyser-build-4>) | 用于事件、时间轴与外部结果对照，demoscope 的精确仓库地址待核对 |

工作区 UI 参照 [启动窗口](../design-previews/09-1-startup-window.html)、[异常跳转](../design-previews/09-2-anomaly-jump-to-workspace.html) 和 [逐条复查](../design-previews/09-3-workspace-review-walkthrough.html)，并与用户提供的窗口与全屏原始预览比对。

## 4. 本轮验收

| 用户样本 | 实际结果 | 本地证据文件 |
|---|---|---|
| 狙击 `5038 / 5090` | 录像玩家 1 在服务器 tick `7098–7189` 开镜，`5038 → 7144` 用 20° 和圆形镜框，`5090 → 7196` 回 90°。圆形遮罩是程序绘制，原版镜片与开退镜过渡待完善 | `scope-after-winger-5038.png`、`scope-final-5090.png` |
| SMG `5382` | `5344–5439` 共 96 帧，确认 `smg_draw → smg_reload → smg_fire → smg_reload`；`5382` 是开火序列 `2/4` | `verified-actions-smg-3717dcd0/` |
| 边锋球员 `6875 / 7151` | `6855–6966` 共 112 帧，`p_fire → p_reload → p_idle`。`6875` 是换弹起点，换弹推进到 `30/37` 后接待机。`7151` 的破面源于无 fixup 的 VVD 映射回退，修正后轮廓可见 | `verified-actions-winger-c3699581/`、`winger-7151-remapped-before.png`、`winger-7151-remapped-after.png` |
| 前后跳转 | `5382 / 6875` 连续或单帧捕获比对相同，前后跳转比对相同。统一关闭 HUD 后两种捕获方式等同于跳转整帧；HUD 开启时差异集中在暂停文本 | `seek-back-hud-off-34cd62a0/`、`single-hud-off-b061439e/` |
| Spy `2673` | `2649` 是 PDA，`2673` 是 `knife_draw 13/31`，`2687` 回 PDA。短 POV 的左轮在 `1384–1426` 切出、`1427–1474` 待机。动作专录另测得开火 `30934–31001`（末读 `14/16`）、换弹 `31002–31078`（末读 `34/41`） | [Spy 动作实测](SPY-OFFHAND-2026-12-06.md) |
| Spy 副手 | 12-06 复跑 `VIEWMODEL-OFFHAND=PASS`，23 项通过。空槽无副手；`EF_NODRAW` 开关帧逐字节相同；口袋表、腕表分别产生 35,579 和 235,721 B 差异，腕表开关正控可复现 | [offhand.log](../../.scratch/accept-dec06/offhand.log) |
| 第三人称主窗格 | `--pane-mode 0 third` 已接上工作区追尾相机。播放 tick `1000` 可见 Spy 背影；`1408` 跟随玩家 1，96 单位，俯仰 0°，BSP 碰撞检测已执行且该帧未命中。自由视角负控的帧哈希与修复前一致，`CAMERA-UI=PASS` | [Spy 背影](../../.scratch/accept-dec06/camera-third-1000.png) · [1408 前后对照](../../.scratch/accept-dec06/camera-third-before-after.png) · [相机门禁](../../.scratch/accept-dec06/camera-ui.log) |
| 音频 | `svc_Sounds` 缺省原点回退从 37/38 到 38/38；模拟 WinMM 8 槽卡死后重新接收事件，故障自检 `failedChecks=0`。短 POV 调度 525 条，全部可解析，分布于 tick `3–25351`，495 条有非零原点，初始 tick 无集中补播。产品静音推进时 tick `128 / 12288 / 25355` 分别消费 `16 / 231 / 525` 条，末段有 23 条资源读取失败 | [音频时序](../../.scratch/accept-dec06/audio-green.log)、[槽回收](../../.scratch/accept-dec06/audio-fault-green.log)、[静音播放 trace](../../.scratch/accept-dec06/audio-real-late.trace) |
| 榴弹 `10444 / 10450 / 10460` | 换弹姿态 `2/21 → 4/21 → 9/21`，枪身应用 7 根骨骼，弹体回到左手旁。弹巢旋转已接入：按 `0.2666 s / 60° 每管 / 63.546° 过冲` 的 Hermite 曲线只转 `procedural_chamber` 子树，play `10428` 定态读数 `angle=240.000 bone=3 rotated=1`，on/off 帧差 7841 字节且 on 两次逐字节相同；详见 [GRENADE-BARREL-2026-12-06.md](GRENADE-BARREL-2026-12-06.md)。本录像检查点稀疏（约 2300 tick 一个、混合窗口 18 tick），混合中间态由自检证明而非截图 | `grenade-verified-10444-pair.png`、`grenade-continuity-10450.png`、`grenade-continuity-10460.png`、`GRENADE-BARREL-2026-12-06.md` |
| 道具 `6110 / 16528` | 服务器 tick `8216 / 18634` 的重叠门记录 14→1，西侧卷帘门恢复 `(-3464,-115,416)`；`16528` 补给柜使用 3 根骨骼，帧 `29/30`。另需与 TF2 同机位核对柜门实际开合 | `map-baseline-verified-6110.png`、`map-baseline-verified-16528.png`、`parent-final-regression.log` |
| 工程师 | 原版扳手与 Jag 的 `pdq_idle_tap` 均在推进，分别覆盖 `11520–11543` 和 `13824–13847`，其他变体未跑 | `wrench-check-wrench-d8f689b1/`、`wrench-check-jag-a5f8cca3/` |
| 投射物 `snakewater` | 已修 `--projectile-models on` 的 3 项差异（`85c9fe61`，默认仍 `off` 以保基线）：(1) TF2 客户端初始隐藏（火箭 `0.2s` / 榴弹与粘弹 `0.1s`：`s1` `pb=27..34` 隐身、`pb=35/+0.105s` 铁炮弹现身、`pb=41/+0.21s` 火箭现身）；(2) 加载期烘焙 `.mdl` `idle` 骨骼变换，消除 `w_rocket.mdl` 90° 偏转（`r15_641`/`r18_641`/`r21_641` 弹头沿下右飞行方向）；(3) 样本间 `slerpTransformRows` 位置线性+旋转球面插值 | `scratch/ab-diag/proj_fixed/png/{r15_641,r18_641,r21_641}.png` |
| 门禁收口（`a9d69de8`） | `verify-fast` 43/43 `PASS`、`warn-check` `new=0`、`gate-lint` & `gate-launch-hygiene` 0 违规、`d2d_shell_probe` 449/42 `PASS`、`viewmodel-offhand-check` `PASS`（660 空/900 隐藏/850 口袋表 50 骨差 35579 B/1408 腕表 26 骨差 235721 B）、`grenade-barrel-check` 48/48 `PASS`、`review-workspace` / `audio-keys` / `camera-ui` / `player-animation` 全 `PASS` | `viewmodel-offhand-check.sh`、`grenade-barrel-check.sh` |

## 5. 交给接手者的执行顺序

- [ ] **候选包实机复验。** 使用桌面 RC2，按 `--projectile-models on`、`--death-visibility on`、`--hide-ragdolls on`、`--move-blend source` 及 D2D 工作区逐项核对，再据实决定默认值和截图基准。

### P0 · 第一人称还原与用户复验

- [ ] **Spy 隐身表与左轮。** 副手独立取样通过空槽、隐藏、同屏、自由视角和回跳验收，`viewmodel-offhand-check.sh` 复跑结果见 §4。`--pane-mode 0 third` 主窗格追尾已验证。仍需采集带 word-0 `TF_COND_STEALTHED (512)` 条件边的录像，接入并验收隐身期间主武器显隐；另需原版同机位动作证据及能播放到 `fire 15/16` 与 `reload 40/41` 的短 POV。 [Spy 实测报告](SPY-OFFHAND-2026-12-06.md)
- [x] **榴弹弹巢。** 提交 `908f99a5` 实现，12-06 普通门禁复跑 48/48，历史变异测试 4/4。补拍 `10444 / 10450 / 10460`，换弹推进 `2/21 → 4/21 → 9/21`，开关差异分别为 `11523 / 11400 / 6964` 个像素，集中于枪身。混合中间态仍需检查点更密的录像，三帧与原版同机位对拍仍待做。 [换弹对照图](../../.scratch/accept-dec06/grenade-reload-on-off.png) · [弹巢报告](GRENADE-BARREL-2026-12-06.md)
- [ ] **动作覆盖与时间线边界。** 已补接 `m_nNewSequenceParity`、`m_hWeapon`、`m_nModelIndex` `lastWriteTick` 写入起点与稀疏 `row.hidden` (`EF_NODRAW`) 抑制（`a9d69de8`），`player-animation-check` 与 `viewmodel-switch-check` A/B 段通过。仍未做：PVS 离开/槽复用完整边界用例、65536 稀疏上限扩展、循环 `frameCount-1` 分母核对、9 职业非默认武器覆盖、士兵 Original 左臂近裁剪/居中偏移、开退镜 `0.3s` 过渡与 Classic 镜框、分屏/画中画全矩阵。
- [ ] **人体动作与死亡。** 此前 `0e354578`/`982e7956`/`29de02f1` 已合入 `--death-visibility`、`--hide-ragdolls`（均默认 `off`）与 `drawCandidates` 副武器/失效槽过滤，且当前 `third-person-weapon-check` 4 职业 `WEAPON-PIXELS=PASS`、`identity` 与 `N1..N3` 通过。注意：因历史提交 `37514d25`（VVD 池映射修复）改动了纹理帧像素，当前 `third-person-weapon-check` `off` 帧及 `a8-move-blend-check` `alpha`/`beta` 均离开 12/4 旧基线，需所有者确认后统一重钉并评估 `alpha`/`beta`/死亡开关默认翻转；另需与游戏对照动作步态、aim 网格与权重细节。
- [ ] **地图道具和投射物。** `--projectile-models`（默认 `off`）已修齐 3 项差异（`85c9fe61`：`0.2s`/`0.1s` 客户端初始隐藏、加载期烘焙 `.mdl` idle 骨骼消除火箭 90° 偏转、`slerpTransformRows` 样本间插值），Snakewater A/B 截帧实测通过；`--quality low-memory` 同步复用。仍未做：对 `6110 / 16528` 与 TF2 同机位验收柜门和卷帘门，补 PVS 重新进入、父句柄复用与动态 brush 对照，以及所有者批准后决定 `--projectile-models` 默认切换与重钉。

### P1 · 工作区、声音与画质

- [x] **启动器内导入与异常跳转。** D2D 同一窗口绘制分析进度和结果，待点击「播放 Demo」或异常行后再加载地图。短 POV 实测结果约 `5.87–6.12 s` 可用，点击至工作区约 `5.22–5.36 s`。播放与异常入口分别停在 tick `0` 和 `11816`，都保持暂停。大型 STV 分析耗时仍需单独测量。 [两条入口验收](../../.scratch/launcher-inline/verify.log)
- [ ] **D2D 工作区。** 已修复全屏自由视角 WASD/左键拖动被 `!windowFullscreen()` 阻断、无条件 `setObserverFocusWorld` 覆盖 FreeLook 焦点以及时间轴 `StripTick` 鼠标按下透传泄漏问题（`a9d69de8`）；`d2d_shell_probe` 449/42、`review-workspace-check`、`camera-ui-check` 全部 `PASS`。仍未做：对照 HTML 逐区核对与交互按键/伤害数字/描边实机全量验收。
- [ ] **音频实机与首帧加载。** D2D 音量和静音已持久化（`a9d69de8`），既有 `audio-keys-check` 通过。12-06 本地补上 `svc_Sounds` 缺省坐标从同包更新后的活跃实体取原点，保留显式及继承坐标；WinMM 所有 8 槽卡死时按秒轮询恢复，每次尝试回收一槽，驱动确认清理后才复用。探针验证见 §4。仍待实机确认开局到后段的声音、暂停与跳转、转身与循环音，并记录冷启动和热启动到首帧的分段耗时。既有 `verify-audio` 有 151 项干跑断言通过、5 项缺失历史录像。
- [ ] **世界材质与黑块。** 复用原截图选同机位，分别抓正常、`--world-albedo`、`--world-depth` 和 `--world-hole-trace` 定位到面。区分缺面、材质解析、图集采样和三向光照贴图，覆盖位移面、天空、水、动态门、道具及低内存档。以 TF2 `LightmappedGeneric`、`gameinfo.txt` SearchPaths、BSP pakfile 与 VPK 为依据。保留 Clean-Matte 历史验收目标，默认翻转前做同机位原版对拍。
- [ ] **相机。** 第一人称检查 Source FOV、手枪与手臂投影及显示条件，第三人称按 Source 的参考机位规则验证平视、抬头、低头、贴墙，自由视角按一秒位移验证普通和 Shift 速度并检查切换连续性。

### P2 · 低配性能、架构与交付

- [ ] **性能与长时间运行。** 记录首次打开至首帧、冷/热加载、FPS、帧耗 p50/p95、峰值/稳态工作集、私有字节、GPU 专用/共享内存、缓存和句柄数，按进程和资源归因之前报告的约 2–2.5 GB。低内存档把 **200 MB** 作为 CPU 内存目标，明确测试的内存指标与平台，同时报告画质和帧率。用 POV、STV 和大地图执行多小时播放、反复前后拖动、换录像与关窗口，检查内存和句柄能否稳定回落。优先查模型/材质驻留、快照归档、音频缓存、异步加载和每帧分配。
- [x] **H1 工作区入口与 N13 录制者身份。** 工作区「转播 HUD」按钮及 `Ctrl+Shift+B` 切换既有转播渲染层，右侧面板独立显示录像的录制者。12-06 用桌面候选包导入真实 POV，分析进度更新 105 次，停留结果页直至点击，工作区从 tick 0 暂停进入，转播 HUD 由按钮开启并报告可见。 [实测日志](../../.scratch/portable-dec06/live.log)
- [x] **N27 便携导出入口。** 包内 `export-video.bat` 接通现有逐 tick 截帧、离线 PCM 与 Media Foundation 编码器。真实片段回读 180 帧，H.264 视频与 48 kHz AAC 双声道音轨，音频非静音且导出未开声卡。入口按 tick 导出，单次上限 4000 tick。 [回读日志](../../.scratch/portable-dec06/verify.log)
- [ ] **接入后的补验。** H1 职业头像和医疗兵充能用真实画面确认，N13 补 STV 录制者及服务器回退用例，N27 补长片同步与缺组件路径，另验 HUD 图集和第二台机器的音频设备恢复。
- [ ] **架构。** 固化输入与证据后再拆 `main.cpp` 的第一人称驱动、时钟、声音和诊断，保留现有进入路径。统一 Source flags、环境变量和启动 trace；视测量结果评估材质数组或按材质分批、共享着色器常量与构建期校验。将门禁逐步改成可移植的行为测试，减少源码变异对布局和时间戳的依赖。先做能支撑验收的拆分，再做大规模整理。
- [ ] **发布收口。** 恢复并记录 D-21 全链具名 SKIP 和缺失素材，冻结候选 SHA、基准输入和验证结果，在第二台 Windows 低配机做干净首启与安装/卸载，覆盖不同显卡和音频设备。跑当前 checkout 实际登记的 `verify-all` 与 `verify-release`，留存构建 identity 和包哈希。默认画质档、发布与推送按所有者批准执行，历史发布记录从旧 SHA 和远端实际状态核对。

## 6. 接手者怎么跑

1. 从 `37514d25` 或后续已核对的提交开始，先看 `git status --short --branch`、`git diff --check`。PowerShell 如果在原会话目录报 `os error 267`，从 `C:\` 启动后用 `Set-Location -LiteralPath` 进入工作树。
2. 复现时固定同一录像、静音、机位、窗口和 settings。播放 tick 用 `scene: clock` 映射服务器 tick，另记 `scene: snapshot` 的 staleness。协议、时钟、骨骼、网格和最终像素各有独立观察点。在 `demo_open_probe --props` 中看到的扫描末尾属性不能用来宣称历史 tick 的实体状态。
3. 优先看 TF2 对应的属性、类、模型、骨骼、动作和实体生命周期。先跑原始证据和最小负控，再修有证据的环节。随手留下前后截帧和 trace；语义相同的顺播、直接跳和回跳用相同 HUD 状态比较整帧。比较武器模型时先锁定 `actual model、sequence、frame、grip、bones`。
4. 取构建锁使用 `tools/lockrun.sh`，本地已有构建复用其 CMake 配置。先跑定向门禁，状态记录为 `PASS / FAIL / NOT RUN / BLOCKED`；素材或机器缺失时记录确切条件。公开导出与私有门禁的可复现范围分别记录。
5. 每次只提交闭环的源码、门禁和必要文档。提交前核对 staged diff、工作树本来已有的改动与产物，保留证据在本地输出目录；完整门禁随候选一起复验。

### Spy 副手最新数据

定向构建通过。`demo_open_probe --scan --snapshot <服务器 tick> --viewmodel-census <demo>` 现可读产品稀疏时间线的 `vm-at-tick`，包含 ViewModel 槽位、持有者、序列、模型和 `EF_NODRAW`。以下样本的副手是实体槽 217、ViewModel index 1。

| 播放 tick | 服务器 tick | 录像里的副手 | 产品验收 |
|---|---|---|---|
| 660 | 2766 | 空槽 | 截图无副手 |
| 900 | 3006 | `v_watch_pocket_spy.mdl`，`EF_NODRAW=1` | 截图无副手 |
| 1408 | 3514 | `v_watch_spy.mdl`，`EF_NODRAW=0`，序列 1；主手另有左轮 | 左轮、腕表同屏。腕表 `idle 40/61`，26 根骨骼、2 个材质段、10707 顶点 |
| 1492 | 3598 | 腕表 `idle 10/61` | 武器切换后可回跳到 1408，前后截图 SHA-256 相同 |

副手由独立录像时间线取样，沿用同一第一人称相机、深度和材质缓存。取样查 `spy-offhand-flags-{2766,3006,3514}.log`，验收查 `offhand-camera.txt`、`offhand-seek-cache.trace` 和配套 `.stdout`。自由视角和空槽、隐藏对照都完成了截帧。切到 1492 曾触发 `0xC0000005`，切枪状态保留了动画绑定指针，而旧动画缓存使用会搬迁元素的 `std::vector`。改为 `std::deque` 后，同一脚本完成回跳和自由视角切换。正控截图见 [Spy 腕表与左轮](../../.scratch/t117-switch-regression-e29YK1/offhand-forward-1408.png)。

主窗格追尾复测用相同录像、设置和客户区，以 `--hidden-window --audio-disabled --playback-speed 64 --capture-tick 1408` 分别运行 `--pane-mode 0 third` 与 `--pane-mode 0 free`。第三人称在 `draw: begin tick=1408` 后、捕获前应出现 `chase: ... traced=1 ... pitch=0.0000 ... viewEntity=1 ... classSrc=workspace`；自由视角不应出现追尾读数。追尾行的 `tick=3155` 是留存服务器快照读数，播放 tick 取 `draw: begin`。

### 低内存档实测

| 改动 | 证据 |
|---|---|
| VPK 索引复用 | 地图与音频挂载的 VPK 与模型查询共享同一索引，原有查询顺序保留。探针 10 个格式用例通过，实装抽样 180/180，`memory-vpk-before.bmp` 和 `memory-vpk-after.bmp` 哈希一致 |
| 地图可见性筛选 | 使用 BSP 原有三角形读取簇信息，仅产出索引，去掉两份完整三角形容器。探针 `visClipIndices=true`，`memory-pvs-before.bmp` 和 `memory-pvs-after.bmp` 哈希一致 |
| PVS 同帧短测 | `koth_bagel_rc11`、静音、相同低内存设置，100 ms 进程采样。工作集峰值 `555565056 → 525361152 B`，私有字节峰值 `938029056 → 899936256 B`，原始数据见 `memory-pvs-{before,after}.samples.csv` |
| 75 秒实速冒烟 | PVS 改动后、音频改动前，静音播放到 tick 4395，峰值工作集 `501899264 B`，峰值私有内存 `899190784 B`，结束前分别为 `481550336 B` 和 `887812096 B`。记录见 `memory-audio-realtime.samples.csv`。采样到时由脚本停止进程 |
| 12-06 当前构建短测 | 同一短 POV、静音、`--quality low-memory`，两次播放到 tick 512。首次绘制 `9.67 / 9.53 s`，其中录像扫描 `4.20 / 4.17 s`，地图资产准备至上传前 `3.35 / 3.32 s`，上传 `0.90 / 0.83 s`。100 ms 采样工作集峰值 `500318208 / 487960576 B`，系统记录的工作集阶段峰值最高 `532254720 B`，私有字节采样峰值 `766615552 / 763617280 B`，句柄数峰值 `477 / 478`。两次均使用现有系统缓存状态。 [采样概要](../../.scratch/accept-dec06/low-memory.log) · [分段 trace](../../.scratch/accept-dec06/low-memory-1.trace) |
| 性能目标 | 200 MB 与多小时稳定性均待验收，下一轮按快照、地图 CPU 数据、GPU 上传、播放中的新增资源分段量测 |

### 音频声道更新

Source 的 `snd_dma.cpp::S_StartDynamicSound` 在改音量或音高找不到活动声道时启动样本，停止命令仍直接返回。播放器原来无条件返回，丢掉了应启动的音频。`sound_timeline_census_probe --self-test` 新增两条断言，修复前 `33/35`，修复后 `35/35`。现有活动声道仍原地更新，也继续通过停止、静音和恢复检查。

相同录像和设置在播放 tick `4395` 均读到 102 条事件，到达静音输出端的数量从 18 增至 41。继续到 tick `24000`，音频游标跟上播放，501 条已处理，372 条到达静音输出端，`missing=23` 包含 20 条空间不可闻。证据在 `audio-channel-{before,after,late}.trace`。实际扬声器输出、原版音质对照和设备恢复仍待验收。源码参考 [TF2 声道启动逻辑](https://github.com/OthmanAba/TeamFortress2/blob/1b81dded673d49adebf4d0958e52236ecc28a956/tf2_src/engine/audio/private/snd_dma.cpp#L5088)。

### 榴弹弹巢实测

探针可用 `demo_open_probe --scan --snapshot 12550 --props 289 <demo>` 查看留存实体。输出给出实际快照 tick，便于核对是否采到了动作。该请求解析到服务器 tick `12508`，武器实体 289 的 `DT_WeaponGrenadeLauncher.m_iCurrentTube=4`，最后写入 `12245`，`m_iGoalTube=4`，最后写入 `12227`。请求 `12380/12700/13380` 同样读到 `4 → 4`。留 `10444` 做换弹对齐对照。接下来从两次属性写入间找开火正控，核对 Source 的 0.2666 秒 Hermite 曲线及 `procedural_chamber` 局部旋转，再验收切换前后和回跳。

### 重跑示例

在 Git Bash 的项目根运行，首个目录变量改成当前 checkout 的构建位置。设置文件取样本里已经验证过的那份；新机器需把资源路径和设置文件换成当地值，并记录差异。

```bash
build_dir=.scratch/t117-audio-clean-EJ0Mt0/build
evidence_dir=.scratch/t117-switch-regression-e29YK1
demo='E:/demo测试/koth_bagel_rc11/POV/testdemo111.dem'
tf='D:/SteamLibrary/steamapps/common/Team Fortress 2/tf'

tools/lockrun.sh replay-handoff -- bash -c '
  source tools/tf2-toolchain.sh &&
  cmake --build "$1" --target tf2_demo_native demo_open_probe model_pose_probe
' bash "$build_dir" >"$evidence_dir/handoff-build.log" 2>&1
build_rc=$?
tail -c 4000 "$evidence_dir/handoff-build.log"
test "$build_rc" -eq 0 || exit "$build_rc"

"$build_dir/demo_open_probe.exe" --scan --parent-rows 8216,18634 "$demo" \
  >"$evidence_dir/handoff-parent.log" 2>&1

TF2_NATIVE_TRACE="$(cygpath -am "$evidence_dir/handoff-10444.trace")" \
  "$build_dir/tf2_demo_native.exe" --tf-root "$tf" --demo "$demo" \
  --hidden-window --audio-disabled --first-person on \
  --settings-file "$(cygpath -am "$evidence_dir/pov-5038-settings.ini")" \
  --window-size 1920x1080 --playback-speed 16 --capture-tick 10444 \
  --capture-frame "$(cygpath -am "$evidence_dir/handoff-10444.bmp")" \
  >"$evidence_dir/handoff-10444.log" 2>&1
tail -c 4000 "$evidence_dir/handoff-10444.log"
```

现有定向入口包括 `viewmodel-switch-check.sh`、`viewmodel-animation-check.sh`、`viewmodel-presentation-check.sh`、`db1-parent-parity-check.sh`、`playback-control-check.sh`、`third-person-weapon-check.sh`、`player-animation-pixels.sh`、`timeline-hud-check.sh` 和 `verify-audio.sh`。先查各脚本的参数、产品路径、是否改源码做变异及证据位置。
