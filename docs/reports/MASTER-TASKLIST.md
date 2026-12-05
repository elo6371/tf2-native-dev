# TF2 Native 总任务清单（2026-11-30 晚间审计修订版，唯一有效版本；本轮 2026-12-02 夜间再修订）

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
| 尾项 | **DB-1**（父级变换 parity） | — | **OPEN（产品缺口）**：参考 dump 为 packet-tick 空间、产品查 server-tick；重生成后仍 4 超差 + 8 无配对（`CFuncTrackTrain` 父旋转不支持）；合并树复跑 `paired=36 max_delta=463061`，门禁保持红，不伪绿 |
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
