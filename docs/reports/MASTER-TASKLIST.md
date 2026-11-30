# TF2 Native 总任务清单（2026-11-30 光照目标修订版，唯一有效版本）

> **本文件是唯一有效的总任务清单**，随每次停工/范围更新并推送 GitHub。
> 上一次修订：2026-11-29 18:55 停工更新版（D-95 收口、CA-06/07 落刀、INCIDENT 处置、窗口 1/2 留档）。
> **本次修订（2026-11-30 01:0x）**：①保留所有者指定的 **TF2 竞技干净哑光光照目标（`LT` 工作线：`lighting=medium + shading=low + phong=off + shadows=off`）** 与子任务 `LT-1`～`LT-4`；②回填窗口 2（`db3-s2`）与窗口 3（`CA-02b`）落地结果，二者已提交并推送；③回填窗口 4 A 段（`task-13 viewmodel-bob`）进行中的实测读数；④**2026-11-30 01:36 停工修订**：窗口 4/5/7 全部完成并合入（§2.11–§2.13）、窗口 6 三件 PASS 一件 NOT DONE（§2.14）、parse-cov 完成（§2.15）、LT-1 已落独立分支 `task/lt1-clean-matte`（未构建未验收）。所有者指定的 LT 目标与既有进度、SHA 之外的一切以本文件为准。
> 冲突时以本文件为准。

## 0. 项目总览

**TF2 Native**：用 C++17 + D3D11 自主实现一个 TF2 `.dem` 演示回放器（不调用 TF2 本体、不复制 Valve 代码），目标产物是 `tf2_demo_native.exe` —— 能解码 Source 引擎 demo 协议、重建世界几何/材质/光照、复现玩家动画与第一/第三人称相机，并输出与参考帧逐字节可比的画面，供整链门禁与目视验收。

| 项 | 值 |
|---|---|
| 开发主库 | `git@github.com:elo6371/tf2-native-dev.git`（私有），分支 `task/merge-all` |
| 公开库 | `elo6371/tf2-demo-player-native` —— **推送 DISABLED**，直到 3A 阶段 1–2 完成 |
| 主工作树 | `D:\TF2_Native_Worktrees\t117-merge` |
| 构建 | CMake 生成器 NMake Makefiles + MSVC 14.44.35207 + SDK 10.0.26100.0（`tools/tf2-toolchain.sh`），Release `/O2 /Ob2 /DNDEBUG`、链接 `/INCREMENTAL:NO` + `/Brepro` |
| 当前 exe（pin 基线） | `native/build-final/tf2_demo_native.exe`，3,814,912 B，SHA-256 `f2ed4073a07b56c114b45e3ad7bb7a743bf32ff0ac860b92beb39d71c8e7164f`（D-95 收口件，两族注册 pin 由它产出） |
| 当前 exe（工作构建） | `native/build-nmake/tf2_demo_native.exe`，3,831,808 B（含窗口 4/5 全部合入），SHA-256 `c855c59d7784b1a29403eda29798ab68d2341c738f68e75dace35aa2c77ccb6c`（l14 四跑 base exe 同此） |
| 唯一锁 | `bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh <owner> -- <cmd>`（锁文件 `proven/.scratch/verify-all.lock`） |
| 交付/证据 | `D:\TF2_Native_Delivery\handoff\2026-11-28\`（88 个文件）、`D:\TF2_Native_Delivery\proven\` |

**代码优先参考的 GitHub 库（分级，严禁复制 Valve 或 GPL 代码）**

| 分级 | 代号 | 仓库 | 用途与边界 |
|---|---|---|---|
| 本项目 | 开发库 | [elo6371/tf2-native-dev](https://github.com/elo6371/tf2-native-dev) | 私有主库（`task/merge-all`）；公开库 3A 前 `DISABLED` |
| **一级权威** | `[S]` 官方 SDK | [ValveSoftware/source-sdk-2013](https://github.com/valvesoftware/source-sdk-2013) | 2025-02 官方 TF2 SDK；动画/BoneMerge/武器视角/光照着色器最新权威 |
| **一级权威** | `[S]` 本地树 | [OthmanAba/TeamFortress2](https://github.com/OthmanAba/TeamFortress2) → 本地 `D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src` | 2020-04-23 引擎+游戏源码快照；**C 组审 diff 的默认 `file:line` 对照树** |
| **一级对拍** | `[DA]` | [wombo14/tf2-demo-analyser](https://github.com/wombo14/tf2-demo-analyser) | Rust；BSP 碰撞/hull trace/插值语义对拍。**GPL-3.0，只对算法、不抄代码** |
| 二级协议 | Parser | [demostf/parser（Codeberg 主库）](https://codeberg.org/demostf/parser) / [GitHub 归档](https://github.com/demostf/parser) | `.dem` 事实标准解析器（v0.7.x）；核对 SendTable/Snappy/Netprop |
| 三级对拍 | `[T3-DS]` | [programmer1o1/demoscope](https://github.com/programmer1o1/demoscope) | 只用于对拍（如 X8 CSV），**不当实现依据** |
| 三级对拍 | `[T3-DL2]` | [PazerOP/DemoLib2](https://github.com/PazerOP/DemoLib2) | 只用于历史 C++ 比特流对拍，已归档，**不当依据** |
| 明确排除 | — | demostf/demo.js、Nocrex/tf2-demo-player | 前者 POV 易错已废弃；后者只是 RCON 管理器 |

**本地工作树（关键项）**

| 路径 | 分支/状态 | 用途 |
|---|---|---|
| `D:/TF2_Native_Worktrees/t117-merge` | `task/merge-all` @ `4834304f` | **主工作树，唯一合入目标** |
| `D:/TF2_Native_Worktrees/t121-viewmodel-bob` | `task/viewmodel-bob` @ `a3069cc9` | 窗口 4 A 段 task-13（已提交待合） |
| `D:/TF2_Native_Worktrees/t14-ca09` | `task/ca09-array-prop` @ `164ed156` | 窗口 4 B 段 task-14 CA-09（已提交待合） |
| `D:/TF2_Native_Worktrees/t25-vmfov` | `task/ca04-n18-vmfov` @ `a7634b7e` | 窗口 4 C 段 task-25 CA-04+N18（已提交待合） |
| `D:/TF2_Native_Worktrees/t26-measure` | `task/ca05-measure` @ `aca53da0` | 窗口 4 D 段 task-26 CA-05 测量（已提交待合） |
| `D:/TF2_Native_Worktrees/t130-d95probe` | `task/d95-probe` @ `4b6832b7`（6 个未跟踪） | D-95 P1 探针树，含 NOT-FOR-MERGE 的 env 开关 |
| `D:/TF2_Native_Worktrees/t129-d847-preclose` | `task/d847-preclose` | `pin-lib.sh`（五段式 pin 回执） |
| `D:/TF2_Native_Worktrees/t130-r1b-wire` | `task/r1b-wire` | R1-b 追尾相机接线 |
| `D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src` | 只读参照 | `[S]` 对照树 |
| `D:/TF2_Native_Worktrees/_playbook` | 只读 | 操作手册 |
| `E:/tf2-work/` | 临时区 | scratch 树/构建/exe 备份（工作区禁止 >50MB 产物）；本轮已把 `.scratch/f/` 8 个历史抓帧目录（≈7.9 GB）移到 `E:/tf2-work/d-archive/` |

另有约 60 个历史 worktree（本次已 `git worktree prune` 6+3 个非存活注册项，剩余待所有者批准）。磁盘：**D: 剩 16.4 G（M1 `>= 15 G` 门槛已满足）**、C: 33 G、E: 143 G。

## 1. 当前状态（截至 2026-11-30）

| 项 | 实测值 |
|---|---|
| HEAD | `d1fbc2aa` `fix(lt1): dual-emit clean-matte/env-force conflict warning to trace`（LT-1 验收收口）；其下 `58954121` parse-cov、`89405fba` 清单（窗口 7）、`3cb0b8a1` export_audio_mix 三 TU 链接修复、`d71a11ee` 清单（窗口 5+4）、`f40855c4` pin 63、`21afad0b`/`0de6aac3`/`9e6e62ab`/`a71bf8f3` 四分支合入、`4d9e1dae` 窗口 5 九补丁、`ee690391` 清单、`6961d662` CA-02b、`806b1e6c` DB-3 S2 |
| 同步 | `ahead 0 / behind 0`（`808327d6..d1fbc2aa` 已推送 `origin/task/merge-all`；该段含 `70c63ef5` merge `task/lt1-clean-matte`、`6becefe5` LT-1 原分支、`d1fbc2aa` 冲突警告双发） |
| 当前 exe | `native/build-nmake/tf2_demo_native.exe` = `268821562d9f96c2912befdbf498bde2ef8243ae9f97fc817650c0453d720b1f`；clean 构建 rc=0 / 297 s / errors=0 / warnings=0 / exe_count=63 / exes_on_disk=63 |
| tracked 修改 | **0** |
| 未跟踪 | 均为 build/evidence/日志/`.scratch/`（`-uall` 千级）；仓库根 69,792 B 垃圾文件 `-` 已删除（m04601 授权） |
| **D-95（原唯一 P0）** | **已收口（CLOSED）**，三判据全绿（见 §2.1） |
| D-84 | **全族已收口**：phase1 40/40 已被窗口 7 替代读数取代（14 臂 PASS，见 §2.13/§4），D84-7 已登记关闭 |
| **LT 光照工作线** | `LT-1` **已合入主线并全项验收 PASS**（`70c63ef5` merge，验收见 §2.16）；`LT-2`～`LT-4` 骨架 patch 已交付（构建+变异过、运行时支撑未补、抓帧 NOT RUN），**按所有者 2026-11-30 拍板：骨架不得合入，须逐轴补齐运行时支撑+抓帧 PASS 后一项一合**（见 §5.1 窗口 8） |
| 窗口 2 / 3 | **已完成并推送**（`db3-s2`、`CA-02b`），两族注册 pin 仍 SAME |
| 窗口 4 | **四段完成并已全部合入主线**（`a71bf8f3`→`9e6e62ab`→`0de6aac3`→`21afad0b`），合入后 clean 构建 rc=0、七个探针自检全 PASS、两族 pin 仍 SAME |
| 窗口 5 | **已完成并推送**（`4d9e1dae`，24 文件 +5570/−6），exe_count pin 62→63（`f40855c4`） |
| 窗口 7 | **已完成并 PASS**（D84-6 替代读数，14 臂 ~10 min，两族帧=已登记 pin） |
| 状态 | 窗口 4/5/6/7 已完成；**LT-1 已合入主线并全项验收 PASS（N1/N2/N3/C/D 全绿，`d1fbc2aa`）**；**chase v2 修复实测有效但不落刀**（applied 0→501、refused 502→1、默认关四臂 BMP 逐字节同；l14 仍报 fails=10，根因=A 的 trace 观测缺口 + C 的 runner 判据缺陷，两者修完重跑全绿才由 F 落刀）；**LT-2/3/4 骨架不合入**，按 LT-3→LT-4→LT-2 逐轴补齐后一项一合；无僵死进程、磁盘 16 G（M1 门槛满足） |

## 2. 本轮已完成（已从任务队列移除）

### 2.1 D-95 收口（原唯一 P0）—— CLOSED
- **Bug S（503/587 场景态分裂）根因**：抓帧期把墙钟切片喂给 `PlaybackControl::advance()`，且 spectator director 在帧层按墙钟推进（`native/src/main.cpp:18608` 唯一 `g_spectateDirector.update`；`native/src/spectate_target.cpp:70` `frameSeconds = nowSeconds - lastNow_`、`:90` `travel = kTickRate * speed * frameSeconds * 2.0`）⇒ 抓帧瞬间相机停在死亡/交接 travel 中途，`scene: staticProps` 用中途 eye 做 PVS，可见静态道具数在 503/587 之间分裂。
- **Bug J（±1 LSB 翻转）根因**：D3D11 设备未禁驱动内部线程优化，运行期 worker 线程重排导致同一像素属性插值末位翻转。已实测否证深度平局（5 像素 D24S8 原始 uint 8 次同）、动画采样（`--trace-instance-digest` 8/8 同）、图集打包（`world_tile_atlas.cpp:63` 确定序）。
- **落刀**：`b27ca295`（3 files）—— 抓帧期 `kCaptureStepTicks = 128` + `captureDirectorSeconds` 累加器（不能用绝对时钟差分，否则第二帧起 `frameSeconds≡0`）；抓帧请求时设备加 `0x8`（`D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS`）。
- **验收（零容差，20 次）**：空载 10/10 帧 `832ba8f3a92e1656`、负载 32 忙循环 10/10 同；深度 20/20 `e8d0195d4687630a`；`capture: overshootClamped=0` 20/20；`deviceFlags=0x8 capture=1` 20/20。
- **两族注册 pin 复测 SAME**：alpha tick 64161 `ea5ac37e…`、beta tick 26866 `605c78ea…`，`REPIN-TWO-FAMILIES=PASS` ⇒ **REPIN 任务取消**。

### 2.2 CA-06 / CA-07（法线向量解码）—— 落刀完成
- `636c3d47`，`native/src/demo_header_net.cpp` +42/−1（`SPROP_NORMAL` 25 位 + `/2047`），snakewater 命中 0，两族 pin 保持 SAME，已闭环。

### 2.3 INCIDENT：build-final exe 于 14:51 被未知重链 —— 已处置
- 旧基线 `51f8e10b…` 正式作废（两次重链均得 `cabc9c73…`/`3,813,376 B` 且重链自比 DETERMINISTIC，与 14:51 的 `241dcf0b…`/`3,814,400 B` 不等 ⇒ 该产物不可复现、不作证据）；`build-final` 已干净重建并刷新 sidecar（新基线 `f2ed4073…`）；`process-watch.sh` 已恢复运行。

### 2.4 窗口 1（F）门禁扫描 —— 部分完成，pin 移动 = 零
- PASS 2：`map-material-matrix`、`attach-weapon-budget`；非回归 3：`capture-sequence`（门禁自身缺陷，交窗口 6）、`lighting-semantics`（`docs/GATES-UNREGISTERED.md:54` out-of-scope）、`material-coverage`（INPUT-BLOCKED，缺 POV fixture）；DEFERRED 6。

### 2.5 窗口 2（E，`db3-s2`）—— 落刀完成（`806b1e6c`）
- 补丁：`db3-e1-file-placement.patch`（3 files +1420/−138）+ `db3-e1-apply-to-merge-all.patch`（4 files +464/−44），锁内顺序 apply、`git add` 逐路径过 D-90 闸、`git apply -R` 反向归零演练全绿。
- **`brush-entity-check.sh:340` `label: unbound variable` 已修**：该 bash 的 `local label="$1" prog="$2"` 会让后续引用变成 unbound，拆成独立 `local` 行后 13 条变异恢复正常。
- 落刀读数：`build_rc=0`、warning C = 0、`BRUSH-ENTITY=PASS scope=full sections=10`、`GATE-LINT=PASS findings=0`、S9b 两臂帧 `87eed5d1…`/`6a74e44d…`、S10 四变异全红（1/4/14/1 assertions）、反向归零 `status_roundtrip_diff_lines=0` / `rej_files_after=0`。
- `.text` pin（口径 = `objcopy --dump-section .text`，非自制 PE 解析）`78919a44d04619d9e60c86c16a9991d471d6915f96faea2c0f4b154208c25d56`，已随代码入库为 `tools/db3-text-pin.txt`（第 8 个文件）⇒ 谁改 `main.cpp` 谁重算。

### 2.6 窗口 3（B，`CA-02b` entity transform interp view）—— 落刀完成（`6961d662`）
- 补丁 `CA-02b-entity-interp-view-v8.patch`（74569 B / 1480 行，12 hunk / 7 文件，`main.cpp` 命中 0）；`git apply --index` 一步落盘+进 index 过 D-90 闸。
- **落地时抓到补丁自身缺陷（已修）**：`native/src/entity_interp_view.cpp` 的 `fillHold()` 无条件 `out.tickA = out.tickB = row.tick;` 会冲掉 `:312-313` 已解出的 bracket ⇒ 探针 `native/tools/entity_interp_view_probe.cpp:233` `the gap hold reports the 100..130 bracket` 必红（1/69）。修法 `if (out.tickA < 0) out.tickA = row.tick;` / `if (out.tickB < 0) out.tickB = row.tick;`（只补未设值），修后 `SELF-TEST OK: 69 assertions`。
- **变异矩阵全绿**：`killed=16 survived=0 controls_run=1 apply_failed=0 build_failed=0 invalid=0 restore_failed=0`，末行 `RESULT: ALL MUTATIONS KILLED BY A NAMED ASSERTION (no-op control green)`。
- 提交内容：7 文件 1374 insertions / 21 deletions（`tf2-libraries.cmake` +2、`tf2-probes-protocol.cmake` +13、`entity_interp_view.h` +179、`anim_trace.cpp` +51、`entity_interp_view.cpp` +413、`demo_open_probe.cpp` +158、`entity_interp_view_probe.cpp` +579）。
- **两族 pin 复测 SAME（跑新 exe）**：`ea5ac37e…`/`605c78ea…` ⇒ 零 pin 移动，属免费回归门内的安全改动。

### 2.7 窗口 4 A 段（D，`task-13 viewmodel-bob`）—— 完成（`a3069cc9` @ `task/viewmodel-bob`）
- 树：`t121-viewmodel-bob`，`git reset --hard f6c5d5b7` 清掉 96 个纯 CRLF 噪声后 apply `v2.patch` + `task-13-v3-pin-value.patch`。
- **真读数缺陷（已修进 v2.patch）**：`testStationaryAndMovingBob` 移动段只跑 120 步（`dt=0.015` ⇒ 1.8 s），而速度受 `dt*320` 限速（`[S] tf_weaponbase.cpp:4306`）需 67 步到 320、lateral 波周期是 `bobCycle*2`（`[S] :4341`）为 vertical 两倍 ⇒ lateral 只到 1.503754，断言 `bob_moving_lateral_max` 必红（78/79）。改 200 步后 **79/79 PASS**。
- **变异全绿**：v2 15/15 KILLED（`applied_failed=0 survived=0`）、v3 M16+M17 KILLED（`RESULT: 1/1 required MUTATION KILLED (M16) + 1/1 optional KILLED (M17)`）。
- 变异脚本两处坑已修：`state.bobTime += dt;` 会让局部变量变未引用 ⇒ `/W4 /WX` 下 C4189 当 error（BUILD_FAILED），改成仍引用该变量；M13 种子插入不可观测（函数尾覆盖）⇒ 改为变异尾行。v3 的全局 `sed` 会连注释一起改写 ⇒ 改行锚定并校验 pin 断言恰 3 条。
- 期望树 fixture 已从干净 `reset+apply` 重生成；补丁 `v2.patch` 20595 B `e60bd0a7…`、v3 `5901 B` `ece58223…`。
- 提交 `a3069cc9`（5 文件），推 `origin/task/viewmodel-bob`；`verify-patches.sh` 八条目全绿（`DRYRUN_OK APPLY_OK IDENTITY_OK`）。

### 2.8 窗口 4 B 段（D，`task-14 CA-09` SendTable array prop）—— 完成（`164ed156` @ `task/ca09-array-prop`）
- 补丁 `task-14-ca09-array-prop.patch` 改 3 文件（`native/include/demo_header.h`、`native/src/demo_header_net.cpp`、`native/tools/entity_message_fixture_probe.cpp`）；`demo_header_net.cpp` Hunk #2 **offset 41 lines**（base 漂移正常，fuzz=0）。
- 探针：`fixture_failures=0`、rc=0；**4/4 MUTATION KILLED**（`RESULT: 4/4 MUTATIONS KILLED BY THEIR NAMED TEST (M1-M4)`），还原后 `fixture_failures=0`。
- **变异脚本三处修正**：①路径归一改 `cygpath -m`（CMakeCache 存 `D:/…` 而 MSYS `pwd` 是 `/d/…`）；②M2 原删解析侧 `demo_header_net.cpp:134-136` 会 SURVIVED —— 探针 `makeArraySummary`（`native/tools/entity_message_fixture_probe.cpp:580-615`）直接构造 `DemoNetworkSummary`，**从不把 SendTable 喂过解析器**，解析侧该段无探针覆盖；改删解码侧 `:670-672` 后 KILLED；③M3/M4 期望标签写错，按实际打红断言更正。
- **新缺陷（登记台账）**：SendTable **解析侧** `arrayElementLowValue/HighValue/HasFloatRange`（`native/src/demo_header_net.cpp:134-136`）无任何探针覆盖。

### 2.9 窗口 4 C 段（D，`task-25 CA-04+N18` 统一投影）—— 完成（`a7634b7e` @ `task/ca04-n18-vmfov`）
- 依次 apply `task-25-vmfov-unified-projection.patch` + `main-cpp-wiring.patch`，6 文件（含新文件 `native/include/viewmodel_projection.h`，已 `git add` 过 D-90）。
- 纯数学探针 `viewmodel_fov_probe.exe`：build rc=0、warning C=0；`contractOk/ca04SourceFov/n18UnifiedPlanes` 全 true；`vmfov54=41.8281 armsNear=1.49399 armsFar=185.254 unifiedNear=0.6 unifiedFar=305.735`。
- 变异 `mutations-task25.sh` **7/7 KILLED**（M1/M2 by `ca04SourceFov`，M3–M7 by `n18UnifiedPlanes`）。M4/M7 的 `sed` 分隔符坑：模式含 `||`，`s|…|…|` 会在第一个竖线截断报 `sed: unknown flag in s command` ⇒ 改 `#` 分隔符。
- **运行期抓帧门禁 `gate-task25.sh` = PASS（13/13 判据）**：`RESULT: PASS (off frame unchanged; on frame shares one projection at 41.8281)`、`GATE_RC=0`。off：`rule=identity unified=0 vertical=90.0000 armsNear=1.740793 armsFar=215.858337 weaponNear=1.337008 weaponFar=183.555511 nearEqual=0 fovMatch=1 bodyDrew=1`；on：`rule=sourceHorizontalFovToVertical unified=1 vertical=41.8281 armsNear=weaponNear=1.337008 armsFar=weaponFar=215.858337 nearEqual=1 farEqual=1 fovMatch=1 bodyDrew=1`。
- **门禁存活要求（重要）**：`bodyDrew=1` 只在 **POV demo**（`E:/demo测试/cp_sultry_b8a/POV/autorecord_2026-06-16_21-42-44.dem`）上成立；用 STV demo（`D:/TF2_Demo_Player/testdata/demos/bb841c6d…cp_snakewater_final1.dem`）时 `bodyDrew=0`、`weaponNear=0`，6 条判据假红（gate 判 FAIL 而非 INVALID）。`--viewmodel` 用 `D:/TF2_Demo_Player/work/_tf2-samples/models/weapons/v_models/v_scattergun_scout.mdl`（Steam `tf/models` 目录不存在，模型在 VPK 内）。

### 2.10 窗口 4 D 段（D，`task-26 CA-05` parity 同 tick 双写实测）—— **已测得，结论=保留规则**
- 树 `t26-measure`（关 `03eb27cf`），补丁 `task-26/measure/task-26-parity-measure.patch`（3 文件 `native/include/demo_tick_audit.h`、`native/src/demo_tick_audit.cpp`、`native/tools/demo_open_probe.cpp`），`demo_open_probe` build rc=0 / warning C=0。提交 `aca53da0` @ `task/ca05-measure`。
- 读数（POV `cp_sultry_b8a/autorecord_2026-06-16_21-42-44.dem`）：`SUMMARY entities=12 tick_span=959..186823 parityWrites=19808 parityChanges=6784 maxPerTick=2 sampleTick=17923 sampleEntity=index=765 monotonic=1`，`coverage: entities=12 tick_span=959..186823 vm_entity_lines=12`。
- **判定：`maxPerTick=2` 且 `monotonic=1` ⇒ 同 tick 双写被观测到 ⇒ 保留 §4 行 6 与 B2**，引用 `sampleTick=17923 / sampleEntity=index=765`；12 个 vm 实体中 6 个出现 `maxPerTick=2`（index 765/777/781/785/789/799），另 6 个为 1。判定表 sha `44c86c31d0d0834110e60b796abeacaacea1792ec5831f7121e713287180ab66` 已核对。
- 证据：`t26-measure/.scratch/ca05-measure/{census.log,summary.txt}`，`MEASURE_RC=0`。

### 2.11 窗口 5（A，九补丁 R1-b/R1-c/WA-1/DB-1）—— **落刀完成并推送（`4d9e1dae`）**
- 起点 `ee690391`（不是 `b2f8fce3`）。顺序 `0001 --3way → 0002 → 0003 → 0008 → 0004 → 0005 → 0006 → 0007 → 0009`，其余八件 `apply_rc=0 / rej=0`。
- **唯一手工并集**在 `native/src/bsp_map.cpp`：ours = db3-s2 的 `bspBrushDynamicClassNames`/`bspBrushNoDrawClassNames`/`brushClassIsNoDrawClip`/`classifyBrushEntityClass`，theirs = 0001 的 `bool BspParser::decodeLumpBytes(...)`，两块全留、ours 在前、落成 2401 行（对 db3-s2 是 +31/−0）。`native/include/bsp_map.h:613/615` 在 `--3way` 下 clean。
- **坑（必须记住）**：并集解出后 `git ls-files -u` 仍有 3 条 stage 1/2/3 未合并项，tree 里已无冲突标记但 index 未清 ⇒ 必须 `git add native/src/bsp_map.cpp`。
- **`exe_count` pin 连改两次**：窗口 5 落刀后 declared=62（base 59 + `collision_world_probe` + `hltv_camera_probe` + `hltv_camera_d48_probe`），而 `verify-all.sh` 原 pin 还是 55；0008 注释写的「60→61」本身就是错的（漏算 CA-02b 的 `entity_interp_view_probe`）。先改 62，窗口 4 `viewmodel_bob_probe` 合入后改 **63**（`f40855c4`）。`build-cmake.sh:82` 数的是**磁盘上的 .exe 文件数**，只有干净构建树才成立（曾有一个 `native/build-nmake/probe_copy.exe` 让计数读 63，已删）。
- 全量 clean 构建：rc=0 / 289 s / errors=0 / warnings=0 / exe_count=62；两族 pin `alpha ea5ac37e SAME`、`beta 605c78ea SAME`。提交 `4d9e1dae`（24 文件 +5570/−6）并推送。

### 2.12 窗口 4 四分支合入 —— **完成（`a71bf8f3`→`9e6e62ab`→`0de6aac3`→`21afad0b`）**
- 按 F 的预演顺序 `ca05 → ca09 → bob → vmfov` 真合并，四条全部 `merge_rc=0`、零冲突、`tracked_dirty=0`。
- 合入后 clean 构建：rc=0 / 291 s / **errors=0 / warnings=0 / exe_count=63**，exe `01af1f75…`；七个探针自检全 PASS —— `viewmodel_bob_probe` 79/79、`entity_message_fixture_probe` `fixture_failures=0`、`viewmodel_fov_probe` `contractOk/ca04SourceFov/n18UnifiedPlanes` 全 true、`collision_world_probe` 104/104、`entity_interp_view_probe` 69 assertions、`hltv_camera_probe` **1101/1101**、`hltv_camera_d48_probe` 73/73。
- 两族 pin 在合入后的 exe 上仍 SAME（`alpha ea5ac37e`/`beta 605c78ea`）⇒ 四次合入是免费回归门内的安全改动。
- **新发现（假红，已交 C 修）**：`hltv-camera-probe-check.sh` 把判据写成精确等值 `SELFTEST=PASS 1065/1065 passed`，而真 exe 今天是 `1101/1101`；包文档 `native/docs/R1B-HLTV-PACKAGE.md` 的权威判据其实是「下限 176 + 分子==分母」⇒ 门禁假红，任何人加一条用例即失效。裁决改为下限语义并补回归样本。

### 2.13 窗口 7（D84-6 phase1 替代读数）—— **完成并 PASS**
- 判据 ①+② 在新 exe `01af1f75…` 上全过：alpha tick 64161 / beta tick 26866 各 7 臂（spd1 once + spd32 once + rep1..5），14 臂 `rc=0`、帧 sha 全同、`spd1 vs spd32` `cmp` 逐字节 IDENTICAL（2,582,406 B）。
- 两族帧等于已登记 pin（alpha `ea5ac37e…30b3` colors=29883 top_frac=0.1054 / beta `605c78ea…7251` colors=26637 top_frac=0.0091）；14 臂 `settings_sha=77bf744c…` / `ui_sha=56e6d6f9…` 全同（settings 未漂移），trace client 全 `1264x681`。
- **耗时口径纠正**：旧预算「spd1 每臂 1013–1039 s」是按未节流模型估的，**作废**；实测 36–55 s/臂，总计 ~10 min。机理：`native/src/main.cpp` 的 `kCaptureStepTicks=128` 让每帧固定推进 128 tick、`advanceElapsed` 里的 speed 只参与时间换算被抵消，主循环又被 `kTargetFrameSeconds=1/120` + `MsgWaitForMultipleObjectsEx` 节流 ⇒ 单臂墙钟与 speed 无关、只与 tick 数成正比。旧「35–40 min」预算由此错误推导。
- **守卫不是恒 ok**（锁外负向对照 6 例）：纯黑/纯白/纯灰 `colors=1`、双色 `colors=2`、98:2 块状 `top_frac=0.9809`、非图 `GUARD=UNREADABLE` ⇒ 全部判 INVALID；真实帧 `colors=29883` 判 ok。
- 证据 `.scratch/f/d846-real/`（`verdicts.txt` 14 行 + `alpha/``beta/` 各 7 个 `frame.bmp` + `notes.txt`），约 119 MB，可复核；脚本 `work/group-f/tools/d846-speed-invariance.sh`（130→640 行，`bash -n` OK、`gate_lint` PASS findings=0），`WORK7-RUNBOOK.md` 记锁内命令序列与失败态处置。
- **RISK-1（留档）**：alpha 的 `colors=29883` 在仓库 HEAD 与 work/group-f 的历史里无出处，本次是首次登记（旧记录只登了 sha 没登 colors）。

### 2.14 窗口 6（C，门禁与四件交付）—— **三件 PASS、一件 FAIL（源码层）**

- **hltv-camera-probe-check.sh 判据改下限语义（PASS）**：删掉写死的 `EXPECTED_CHECKS=1065`/`EXPECTED_LINE`，改判「解析 `n/d`，要求 `n == d && n >= 176`」，176 是 `native/docs/R1B-HLTV-PACKAGE.md` 那张表里的 `ASSERT_` sites 地板值（`grep -c ASSERT_ native/tools/hltv_camera_test.cpp` = 179，地板 176 对得上）。真 exe（sha `ecc6a03e2415774c338b692f77fee447755b4ad9f096fa3c908a51098a9b98f6`）实测 `SELFTEST=PASS 1101/1101 passed` → `HLTV-CAMERA-PROBE=PASS checks=1101 floor=176`。self-test 18 项 0 失败、gate-lint findings=0。
- **D-85 门禁装机 + 端到端（PASS）**：装的是 v2 `ac76653210d52bf09abce9ce97004214b2db38ac14ef3ce6ec1f85e1e1271a39`（306 行，v1 `d6384e5b…` 备份在 `backups/proven-tools/`）。持锁无参真跑：`P4-FX-AURA=PASS checks=16` rc=0（含 stale=3 ≤ 8、两帧同尺寸 2,582,406 B、delta 差异 58930 B ≥ 1000）；负向对照 stale=946 必红（`gate fails=1`）两次独立各中一次。self-test 40/0。
- **export_audio_mix 链接缺口（PASS，且推翻原登记）**：BEFORE 臂在 `d71a11ee` 上真跑 → `build_rc=2` + **8 个 LNK2019**；缺的不是 1 个 TU 而是 3 个：`entity_dormant.cpp`（CA-01 v2）、`entity_transform_track.cpp`（CA-02a v4）、`travelled_track.cpp`（D84-3/X1）。补丁 `work/group-c/window6/export-audio-mix-missing-tus.patch`（14 行）三 TU 全补 → AFTER 臂 rc=0，exe 723,456 B，`--help` rc=0。该修复已由 `3cb0b8a1` 提交进主线（11 行）。原 12 行件 `export-audio-mix-entity-dormant.patch` 保留为「不完整」登记件，不删。
- **l14 四跑 —— 10:08 真跑完成但 FAIL（源码层缺陷）**：v5 重钉锚点 `12145/14865/19385` + provenance `01af1f75…` 后，v6 脚本锁内 09:49–10:08 全长构建完成（`base.exe`=`01af1f75…` 与 pin 一致，`patched.exe`=`c60c4882…`），`0b precheck PASS`。节拍类判据全绿（BASE/PATCHED-REPEATABLE、BASE-EQ-PATCHED、DEFAULT-OFF、CHASE-CHANGES-FRAME、P2、source clean），但 `CHASE-TRACE-MISSING`/`CHASE-REFUSED` FAIL（`applied=0 refused=502`），四类抓帧 `frames_ok=0/4`（viewEntity/m_iClass 空）。根因：trace 里每条 `chase: tick=… refused=no-target`，`chaseTargetResolved` 恒假 —— 补丁 `main.cpp:14865` 用 `g_scenePovEye.eye` 配 chase target，但 POV 目标解析未亮。属源码/补丁层缺陷，非 v5 锚点或 provenance。结论 `L14=FAIL fails=10 frames_ok=0`，`LOCKRUN_RC=5` 但 `LOCK_POST=RELEASED`、主树已复原（`RESTORED_SHA=163bc6a6…`）、无 chase 内容提交主线。`colors=1` 守卫本轮无读数（settings 无 colors 键、trace 无 colors 行），按 NOT RUN 记，未虚报 PASS。
- **chase camera 越权落刀（已处置）**：窗口 6 曾在主树直接落 chase camera（`native/include/chase_camera.h`、`native/src/chase_camera.cpp`、`native/src/main.cpp`、`native/cmake/tf2-libraries.cmake`），触碰 §3 第 5 条「F 是唯一 `main.cpp` 落刀人」。已按 A 处置：unstage + 主树复原 + 落刀内容另存 `work/group-c/window6/chase-camera-r1.patch`（28,287 B，4 文件）。四跑 10:08 已在主树锁内真跑完成（`L14=FAIL`，源码层 chase target 缺陷，见 §5.4）。
- **环境异常留档**：窗口 6 期间 `hostlock.sh status` 多次报 `product_running_without_lock=1`（`tf2_demo_native.exe` PID 28332，抓帧目标 `.scratch/f/d846-real/.guard/preflight/probe.bmp`）—— 是窗口 7 的守卫预检在无锁状态下抓帧，不是窗口 6 的。

### 2.15 task-35 SendTable 解析侧 array prop 覆盖（parse-cov）—— 完成（`58954121`）

- 唯一改动 `native/tools/entity_message_fixture_probe.cpp`（+207/−0）。新 fixture `fixtureDataTableArrayElement()` 走**真实解析链路** `parseDemoHeader → indexDemoCommands → scanKnownDemoMessages` → `native/src/demo_header.cpp:279-288` 的 command-6 分支 → `readDataTableBody`，合成 1072 字节头 `.dem`（`net_NOP` 包 + datatable body：`DT_TestViewModel` 的 Int `m_iHealth` + Float 元素 prop `flags=256` + Array `m_flPoseParameter`），28 条断言落 `sendTableSchemas`。
- 读数：基线 `fixture_failures=0`/72 PASS → GREEN 0/100 PASS → RED（变异注释 `native/src/demo_header_net.cpp:135`）**2**/98，红的两条正好是 `element high 1.0 came from the element prop` 与 `flatten keeps the element high 1.0`，无其他误伤；恢复后回 0 且该文件 `git status` 为空。另加 8 条负向对照（`elementFlags=0` 时 `props.size()==3`、`hasFloatRange=false`、`high=0.0`、`type=Int`）。
- **关键发现**：task-35 原文要求的 `readDataTablePacket` 是**死代码**（匿名 namespace、`demo_header_internal.h` 未声明、全仓库零调用者）⇒ 改测真正被产品走的 command-6 body。

### 2.16 LT 光照工作线（2026-11-30：**LT-1 已合入并全项验收 PASS**；LT-2/3/4 骨架已交付、运行时支撑待补）

- **LT-1 落刀**：`6becefe5` @ `task/lt1-clean-matte`（2 文件 +94），文件 sha `main.cpp`=`286661264e0e0ec373dc9e317f36a3ba5efc51b91eda756a6c4352e4b3313f92`、`main_cli.h`=`dd70933d5a8cddfa07911e9b2b31c48de6a1cf5ab0e30d33962d49f137b4ac3e`。
- **LT-1 构建/自检 PASS**：独立树 t40-lt1 `build-nmake-lt1` 全长编译 rc=0、CMAKE_CONFIG_RC=0、63 exe、error C=0、warning C=0（MSVC 19.44.35227.0 / SDK 10.0.26100.0），日志 `work/group-e/lt/.scratch/build-lt1.log`。六类探针自检与合入后基线逐字相同：viewmodel_bob 79/79、viewmodel_fov JSON 全 true（vmfov54=41.8281）、entity_message_fixture `fixture_failures=0`、collision 104/104、hltv 1101/1101、entity_interp_view 69 assertions。`.text` pin（`objcopy --dump-section .text` + sha256sum）旧 `78919a44d04619d9e60c86c16a9991d471d6915f96faea2c0f4b154208c25d56` → 新 `b5d7cb9e45868966fdcf5df58e4257904eb08446dfc656ea95d89473202fcc83`，原始 dump 在 `work/group-e/lt/.scratch/pin/`。
- **LT-1 正式 A/B 验收 DEFERRED TO LEAD**（未执行，**不得宣称 LT-1 验收通过**）：N1 两族 pin 用 `D:/TF2_Native_Delivery/handoff/2026-11-28/repin-two-families.sh`（`proven/` 下无此脚本），不传 `--exe`，必须 lockrun 包住；N2 因 `lighting-semantics-check.sh:86` 硬编码 demo `autorecord_2026-07-02_13-26-46.dem` 全盘不存在，原样跑必 fail-closed ⇒ **BLOCKED**（需所有者提供 demo 或授权替代口径，不许改六条像素断言）；N3 栏 A 抓帧每臂显式 `export TF2_NATIVE_WINDOW_SIZE=1280x720`。栏 A/B/C 分栏口径见 `work/group-e/lt/LT-1-ACCEPTANCE.md`：栏 A 五项（dlight/specular/bump/phong/worldEnv）变异必红，栏 B 四项（rim/HDR+colorCorrection/colorCorrection/shadows）本仓库无实现只记常量读数，栏 C 有意不动。
- **LT-2/3/4 设计完成**（`D:/TF2_Native_Worktrees/t117-merge/work/group-e/lt2/`，每项 DESIGN.md + ACCEPTANCE.md + 纯 patch，`git apply --check` 全 OK、NOT_IGNORED）：LT-3（118 行 patch）用 t13 槽位（t12 已被 leaf cube 占用），只做 diffuse warp、不碰 `$phongwarptexture`；LT-4（68 行）不动 96B stride（leaf37f 护栏）；LT-2（57 行）固定 `r_worldlights=4` / `r_worldlightmin=0.0002`；三轴 CLI-only 默认关，A/B/C 三栏验收 + 变异必红结构式 + `colors=1` INVALID。`[S]` 行号由 agent 在 `_refs` HEAD=`1b81dded` 上逐行核实。待实现阶段另开任务。（后续：tb-impl 已在独立树完成三轴骨架，见下。）

- **LT-1 正式验收全绿（2026-11-30，lead，最终 exe `26882156…`）**：N1 两族 pin SAME（alpha `ea5ac37e…` colors 29883、beta `605c78ea…` colors 26637）；N2 六像素断言全 PASS（determinism 0/0、bump-alone 0/0、dynamic brighter=0、specular darker=0；记录值 dynamic 2433817 / specular 48084 / bump-under-dynamic 1641012，换 demo 不沿用 pl_odyssey 精确 pin）；N3 ON 态 ON-1..ON-9 全 OK；C 非法/缺值 rc=13 且无 frame（产品走 `OutputDebugStringW`，stdout/stderr 恒 0 字节，输出串只在 debugger channel）；D 优先级 `--world-env-force` 被 clean-matte 压制（cubemap mode=0 + trace 冲突警告）。驱动 `work/lead/lt1-final-driver.sh`、`lt1-n2n3-wrapper.sh`、`lt1-cd-driver-v2.sh`。
- **LT-1 验收期产品改动**：`d1fbc2aa` 在 `native/src/main.cpp:8367` 的 `if (forceWorldEnv)` 分支增一行 `traceFmt("gpu: lighting-preset conflict …")`——原来只走 `OutputDebugStringW`、trace 无该行，D 栏无从断言。
- **LT-2/3/4 骨架交付**（`work/group-e/lt2/IMPL-RESULT.md`，sha `d20b2eb…`）：三独立树 base `0c9e05ed`，CMAKE_RC=0 / BUILD_RC=0 / ERRORS=0 / WARNINGS=0 / EXES=63，/W4 零新警告，变异 14/14 KILLED。**关键限制：patch 是骨架，缺 A 栏运行时支撑（capture trace、flag→cbuffer z/w、LUT 上传、BSP `dworldlight_t` 解析、`r_worldlights` 常量、`colors=1`→INVALID 门禁均不存在），抓帧 NOT RUN ⇒ 构建+结构变异通过 ≠ 整轴 PASS。** 合入时须带 ``[] (CliParseEnv&, ...)` ` 的 /WX C4100 修正（t43:`main_cli.h:598`、t44:`:600/607`、t45:`:598`）。
## 3. 硬规则（优先于一切时间表）

1. **先找参照再写计划**：每条计划附 `[S]` 或 `[DA]` 的 `file:line`；`[T3-DS]`/`[T3-DL2]` 只作第三级对拍。无出处 C 拒审。
2. **先审代码再验证；diff 先给经理再编译**。不复制 Valve 源码。补丁 PASS 必须附一次性树的编译结果（D-82）。
3. **锁**：唯一 `lockrun.sh`；抓帧/构建/mutation/`cl /Zs` 必须持锁；纯 `git apply`/`commit` 不编译可不取锁。门禁脚本一律**绝对路径**（D-60）；传给产品的环境变量路径先 `cygpath -m`（D-61）；拿不到锁 `rc=2`。
4. **门禁进锁前**过 `bash -n` + `tools/gate-lint.sh` + `--self-test`。
5. **F 是唯一合入人与唯一 `main.cpp` 落刀人**；新 CLI 开关走 `wWinMain` 前预消费区 + `continue`（防 C1061）。
6. **默认关必须逐字节不变**；每臂写 `--window-size 1280x720`（客户区 1264x681）、**禁 Performance 档**、记录完整 argv 与 pre-launch settings sha；抓帧守卫 fail-closed（`colors=1` 判 INVALID）；**禁止写容差**。
7. `/W4` 零新警告；`evidence/` 与构建目录不提交；trace 代码写 `anim_trace.cpp`。
8. **D-90 构建闸**：带新源文件落刀必须**构建前 `git add`**；**禁止任何目录级 `git add -A <dir>`**（`native/build-final/` 未被 ignore，1782 个产物会被卷进 index），一律逐路径加。
9. **patch 判据不依赖实现**：apply 到干净树后逐文件 `cmp` SAME + `git status` 归零；Windows 上该机 `diff` 是 WinuxCmd 版，hunk header 可能不准 ⇒ 优先 `git apply` 与 `cmp`。
10. 目视由所有者做，经理回填 `visual-review/`；发帖前 grep 清理本机路径；`public` 推送保持 DISABLED。

### 3.1 目标视觉与光照契约（2026-11-30 所有者定：Clean-Matte 竞技干净档）

所有者明确目标画面效果为：**画面极其干净、人物亮度均匀清晰、无油亮高光、无实时阴影噪点、性能开销极低**，逐项对齐以下 TF2 实机 cfg 参数：

| 维度 | TF2 cfg 参数 | 渲染器实现语义（`LT` 工作线） |
|---|---|---|
| **世界受光** | 静态 BSP Lightmap（VRAD 烘焙）+ `mat_hdr_level 0`、`mat_colorcorrection 0` | 复用 `CA-03`（Gamma 量化域 + Overbright 2.0 消除暗部色带），LDR 直出，不做 HDR/Bloom/后期调色 |
| **人物/武器直接光** | `r_worldlights 4`、`r_worldlightmin 0.0002`、`mat_disable_lightwarp 0` | 从 BSP `LUMP_WORLDLIGHTS` 取角色位置最强的 **4 个静态世界光源**，按 Half-Lambert $t = (\mathbf{N}\cdot\mathbf{L})\times 0.5 + 0.5$ 查 1D Lightwarp LUT，柔和过渡不死黑 |
| **人物环境光** | `r_ambientboost 1`、`r_lightaverage 1` | 6 面 Ambient Cube 开启跨 visleaf 平滑过渡与暗区提亮，防止角色进阴影/室内突然发黑 |
| **明确关闭项（降开销、去噪点）** | `r_dynamic 0`、`r_maxdlights 0`、`mat_bumpmap 0`、`mat_specular 0`、`mat_phong 0`、`r_rimlight 0`、`r_shadows 0`、`r_shadowrendertotexture 0` | 彻底关闭实时动态点光、法线贴图、Cubemap 反射、Phong 镜面高光、轮廓光与全部实时/脚底阴影；人物呈纯哑光卡通漫反射 |

## 4. 里程碑

| 里程碑 | 触发条件 | 状态 |
|---|---|---|
| **M0 D-95 & D-84 收口** | D-95 收口 + D84-6 替代读数 + D84-7 | **M0 ✅ 全收口**：D-95 CLOSED、D84-6 替代读数 ✅（窗口 7，14 臂 PASS）、D84-7 已关闭并解除暂停 |
| M1 整链摸底跑 | M0 + G0-3 + D: `>= 15 G` | 未开始（M0 ✅、D: 现 16.4 G，**门槛已满足**） |
| M1′ 摸底归因 | M1 跑完 | — |
| **M2 统一翻默认** | `DB-5` / `CA-02` / `CA-03` / `D-33a·b` / `FP` / `WA-1` / **`LT-1..4`（Clean-Matte 光照档）** 全绿 | 未开始（`CA-02b` 已落） |
| M3 重生成基线 + D-34 强制 apply + 目视 | M2 完成 | 未开始 |
| M4 N28 冻结 | M3 目视全「是」 | 12 月中旬 |
| M5 N29 干净走查 | M4 + **第二台 Windows（所有者 12-05 前）** | 未开始 |
| M6 N30 整链 14/14 PASS | M5 完成 | — |
| **M7 v0.1.0 私有 Release** | M6 完成 | **12-23～12-28** |

**D84-6 phase1 判据改判（2026-11-29 裁决）**：新判据 = ① 速度无关性（同 exe 同 tick，spd1 与 spd32 两臂帧逐字节相同）+ ② 重复确定性（spd32 臂再跑 5 次全同），tick 取 64161 与 26866，脚本 `work/group-f/tools/d846-speed-invariance.sh`；原 40/40 按 `D84-6-PHASE1-DEFERRAL.md` 继续 defer 但理由写「判据已被更直接的确定性证明取代」。

**D84-6 phase1 替代读数 ✅ 已结（2026-11-30，窗口 7 / w7-prep）**：新判据 ①+② 在新 exe `01af1f753e013146c03c47e1b67410e52d064f5b33edaaf8f20f1feaebef79b0` 上全过——alpha tick 64161 与 beta tick 26866 各 7 臂（spd1 once + spd32 once + rep1..5），14 臂 rc=0、帧 sha 全同、spd1 vs spd32 `cmp` 逐字节 IDENTICAL（2582406 B），两族帧等于已登记 pin（alpha `ea5ac37e…30b3` / beta `605c78ea…7251`），colors 29883 / 26637（守卫负向对照 6 例全红：纯黑/白/灰 colors=1、双色=2、98:2 块 top_frac=0.9809、非图 GUARD=UNREADABLE）。总墙钟 ~10 min，**旧预算「spd1 每臂 1013–1039 s」作废**（未节流模型估法；实测 36–55 s/臂，因每帧固定推进 `kCaptureStepTicks=128` tick 且主循环按 `kTargetFrameSeconds=1/120` 节流）。证据 `.scratch/f/d846-real/`（verdicts.txt 14 行 + 14 个 frame.bmp + notes.txt）。

## 5. 剩余任务队列

### 5.1 立即可做（窗口制串行，锁由 lead 派发）

| 窗口 | 组 | 任务 | 前置/要点 |
|---|---|---|---|
| ~~4~~ **已完成并合入** | D | `task-13` ✅ `a3069cc9` / `task-14` CA-09 ✅ `164ed156` / `task-25` CA-04+N18 ✅ `a7634b7e` / `task-26` CA-05 测量 ✅ `aca53da0` | 四段全绿并已按 `ca05→ca09→bob→vmfov` 合入 `21afad0b`（零冲突），合入后 clean 构建 rc=0 / warnings=0 / exe_count=63，七探针全 PASS，两族 pin SAME |
| ~~5~~ **已完成** | A | 九补丁 `0001→0002→0003→0008→0004→0005→0006→0007→0009` | 已落 `4d9e1dae` 并推送；`bsp_map.cpp` 一处并集（ours 在前，+31/−0）、并集后必须 `git add` 清 `git ls-files -u`；两族 pin SAME |
| **6**（主体完成，剩 1 件） | C | ~~6 个 DEFERRED 门禁~~ + ~~补 `entity_dormant.cpp` 进 PRODUCT_TUS~~ + ~~D-85 门禁装机~~ + ~~`l14-run-v4` 落盘~~ + ~~修 `hltv-camera-probe-check.sh` 判据~~ | **三件 PASS**（hltv 地板 176 语义、D-85 v2 端到端、export 三 TU 链接，见 §2.14）；**NOT DONE 一件**：`l14` 四跑 —— 需先把三条锚点重钉到 `main.cpp:12145/14865(或14914)/19385`、把 `BASE_EXE_SHA_PROVENANCE` 从 `b27cc353…` 重钉到 `01af1f75…`，再锁内 `rm -rf native/build-chase` + 全长构建（10–15 min）+ 四类抓帧 |
| ~~7~~ **已完成** | F | D84-6 phase1 替代读数（速度无关性 + 5 次重复） | **PASS**：14 臂 ~10 min（旧 35–40 min 预算按未节流模型估的，作废），证据 `.scratch/f/d846-real/`，脚本 `work/group-f/tools/d846-speed-invariance.sh`（640 行，bash -n OK / gate-lint findings=0） |
| **8**（LT-1 已完成；LT-2/3/4 逐轴推进中） | **E / D / F** | **`LT-1`～`LT-4` Clean-Matte 竞技光照档落地（默认关，不破现有 pin）** | **LT-1 已完成并全项验收 PASS（合入主线 `70c63ef5`，验收 `d1fbc2aa`，见 §2.16）**；~~LT-1 已落刀~~（`6becefe5` @ `task/lt1-clean-matte`，2 文件 +94，`git apply --check` 在 `58954121` 上通过）：`main_cli.h` 三个 inline 变量 + `kFeatureFlagTable` 一行 `--lighting-preset clean-matte|default`（非法值 `++Rejected` → `return 13`），`main.cpp` 四处：参数循环后统一 apply（`dynamicLighting`/`specular`/`bumpMapping`/`materialBump`/`bumpMap2`/`detailLayer`/`shadows` 全 false）、`main.cpp:8317` 后压 `mapMaterialParams.envMap=false`、`main.cpp:10399` 后 viewmodel `effects.phong.parsed=false`。**独立树已构建 PASS**（t40-lt1 `build-nmake-lt1`：rc=0、63 exe、0 error/0 warning，六类探针自检全同基线；`.text` pin 旧 `78919a44…` → 新 `b5d7cb9e…`）；**正式 A/B 验收 DEFERRED TO LEAD**（gate 硬编码 demo `autorecord_2026-07-02_13-26-46.dem` 全盘不存在，N2 原样跑必 fail-closed，已登记阻塞；repin 用 `handoff/2026-11-28/repin-two-families.sh` 不传 --exe）。**LT-2/3/4 设计完成**（`work/group-e/lt2/`，LT-3 118 行/LT-4 68 行/LT-2 57 行 patch，`git apply --check` 全 OK）：LT-3 用 t13 只 diffuse warp 不碰 $phongwarptexture、LT-4 不动 96B stride、LT-2 固定 r_worldlights=4/r_worldlightmin=0.0002，均 CLI-only 默认关，待实现 |

### 5.2 新增 `LT` 光照工作线细化清单（对接 §3.1 契约）

| 序 | ID | 负责 | 具体内容 | `[S]` 参照方向（开写前 C 核实精确行号） | 验收（默认关 OFF-inert 逐字节不变） |
|---|---|---|---|---|---|
| 1 ✅落刀 | **LT-1** | E / F | 新增 `--lighting-preset clean-matte`（默认关）：一键关闭 `bumpMapping`、`specular`、`phong`、`rimlight`、`shadows`、`dlight`、`hdr/colorCorrection`（LDR 直出），仅保留地图漫反射 + `CA-03` Gamma Lightmap 与模型纯哑光通道 | `[S] materialsystem/stdshaders/lightmappedgeneric_dx9_helper.cpp`、`vertexlitgeneric_dx9_helper.cpp` | 默认关两族 pin 逐字节不变；开启后 trace 确认 `bump=0 spec=0 phong=0 rim=0 shadows=0 dlight=0 hdr=0` |
| 2 | **LT-2** | E | BSP `LUMP_WORLDLIGHTS` 解析 + 动态物体 Top-4 静态世界光源选择（`r_worldlights 4`、`r_worldlightmin 0.0002`）：按角色/武器位置计算距离衰减与可见性，选出最强 4 盏静态光源写入实体 Constant Buffer | `[S] public/bspfile.h`（`dworldlight_t`）、`engine/cl_main.cpp` / `engine/l_studio.cpp`（worldlight 排序与裁剪） | trace 输出 `worldlights: total=.. active<=4 minThresh=0.0002`；变异 `worldlights=0` 必红 |
| 3 | **LT-3** | E / D | 角色/武器/Viewmodel 像素着色器实现 Half-Lambert（$t = (\mathbf{N}\cdot\mathbf{L})\times 0.5 + 0.5$）+ 1D `$lightwarptexture` 查找表（`mat_disable_lightwarp 0`；优先加载 `.vmt` 指定的 lightwarp 贴图，缺省用 TF2 默认 1D LUT） | `[S] materialsystem/stdshaders/common_vertexlitgeneric_dx9.h`（`DoLightWarp` / Half-Lambert） | 背光面不再死黑；变异禁用 lightwarp（退化为 `max(0, N·L)`）像素差显著并触发门禁失败 |
| 4 | **LT-4** | E | Ambient Cube 空间平滑（`r_lightaverage 1`）与暗区提亮（`r_ambientboost 1`）：在现有 6 面 `leafCube` 采样上增加平滑插值与暗角 boost，防止人物进阴影/室内发黑或亮度跳变；配套 `clean-matte-lighting-check.sh` 门禁 | `[S] studiorender/r_studiolight.cpp`（`ComputeAmbientCube` / `ambientboost` / `lightaverage`） | 暗区角色平均亮度达标且跨 leaf 移动无阶跃；关 `ambientboost` 变异必红；附所有者目视对比图 |

> **所有者 2026-11-30 拍板（LT-2/3/4 合入闸门）**：三轴骨架 patch 虽构建+变异自测通过，但**缺 A 栏运行时支撑、抓帧 NOT RUN ⇒ 不得合入 `task/merge-all`**。按 **LT-3 → LT-4 → LT-2** 顺序逐轴补齐运行时支撑（capture 行、flag→cbuffer 写入点、LUT/VTF 上传、BSP `dworldlight_t` 解析、`r_worldlights`/`r_worldlightmin` 常量、`colors=1`→INVALID 门禁），**每轴拿到 OFF 态两族 pin SAME + ON 态 A 栏抓帧验收 PASS 后，再由 F 合入一项**；全部合完再复跑两族 pin + 全探针。理由：LT-1 之所以敢合，是因为 OFF 两族 pin SAME + ON 六像素断言全绿；骨架进主树只会放大合并冲突面并制造"已合入"假象。

### 5.3 各组剩余队列

- **A 组**：`R1-b/c` 收尾（1000 条射线逐值对拍、5 处签字项）、`WA-1`（`EF_NODRAW` + `m_iState != 2` 具名拒绝）、`R1-d`（6 处 `setObserverDemoViewWorld` 收敛，与 G0-3 合并、仍 blockedBy task-18）、`DB-1`（推车 prop 父链 3 tick 对拍）。
- **B 组**：`CA-02c` 产品侧 `interp:` 发射器（新代码全进 `anim_trace.cpp`，`main.cpp` 只 1 include + 2 预消费开关 + 1 return 13 + 4 挂点；分母用 Σ 逐帧 distinctEntityIndex 并加 `uniform=%d` 对账）、`A8/A11/A12` v0.2 移植清单（A12 不含 FLINCH）、`G0-4` 前的 parser 补遗。
- **C 组**：随到随审（含 `LT-1..4` 的 `[S]` 出处审查）、`D-85` 核查、门禁补齐（`l14-run-v4`、`CA-02d entity-interp-check.sh`、`hltv_camera_probe` 门禁、`clean-matte-lighting-check.sh`）；`R1-e` 已关闭。
- **D 组**：窗口 4 四段已完成（四分支待 F 合入）；后续 `FP-6` 合入主线、配合 E 组在 Viewmodel 着色器接入 `LT-3`（Half-Lambert + 1D Lightwarp，关 Phong/Bump/Rim）。
- **E 组**：`DB-3 S2` 已落（`806b1e6c`）→ `DB-4` 账目配平与门禁、`CA-03`（`--world-lightmap-encode linear/gamma`，默认关）、**`LT-1`～`LT-4`（Clean-Matte 竞技光照档主力实现）**。
- **F 组**：`G0-1a → G0-4`（先补写 `docs/G0-1-DESIGN.md`）、`D-22` 显式 exe、`D-32 (a)+(c)`、接 `LT-1` 开关进 `main.cpp`、运维（D: 空间日报、`git worktree prune` 待批准、窗口 5 的九补丁合入、窗口 7 读数、M1 整链）。

### 5.4 关键缺陷台账（精简）

| 编号 | 摘要 | 状态 |
|---|---|---|
| **D-95** | 相机眼位 + 1-LSB 抖动 | **CLOSED（本轮）** |
| **D-84** | 确定性总族（D84-1..5 已合、phase8 PASS） | **全族 CLOSED**：phase1 替代读数 ✅ 已结（窗口 7）；D84-7 已登记关闭 |
| D-21 / D-22 / D-32 | 整链 14/14；门禁改写用户配置；抓帧确定性 | OPEN（挡 v0.1） |
| D-34 | FP-1 三门补显式 argv | DEFERRED（M3 强制 apply） |
| D-35 | D-33 旧对比右图穿模疑点定案说明 | PENDING CLOSE（E/lead） |
| D-51 | 纹理预算下限 384 静默抬高 | OPEN（随 G0-1 修） |
| D-85 | 63000 `stale=946` 正确性 | OPEN（C，窗口 6） |
| D-89～D-92 | 根级脚本缺 `--quality`/`--window-size` 等 | OPEN（P2/P3） |
| `pin-lib.sh` 路径耦合 | 拷到临时目录 `--selftest` 假红 | OPEN（不阻塞） |
| `brush-entity-check.sh:340` | `label: unbound variable`（`set -u`） | **CLOSED（窗口 2）** |
| `export_audio_mix_probe.sh` PRODUCT_TUS | **缺 3 个 TU 不是 1 个**——BEFORE 臂真链接实测 8 个 LNK2019：`markEntityDormant{Resident,Departed}`/`clearEntityDormantSlot`（`native/src/entity_dormant.cpp`）+ `appendEntityTransformSamples`/`markEntityTransform{Resident,Departed}`/`clearEntityTransformSlot`（`native/src/entity_transform_track.cpp`）+ `appendTravelledSamples`（`native/src/travelled_track.cpp`）；全部由 `native/src/demo_header_entity.cpp` 的 `readPacketEntities`（调用点 :329/:351/:355/:413/:447/:486/:489）引用 | **CLOSED（`3cb0b8a1`，三 TU 全补；AFTER 臂 rc=0 exe 723,456 B，`--help` rc=0）** |
| `task-13` 采样窗口 | 120 步不足以到达 lateral 峰（1.503754 vs 1.6） | **CLOSED（窗口 4 A 段，改 200 步）** |
| `verify-all.sh` exe_count pin | 长期少 1（pin 55 而实际 58→59），窗口 5 后应为 62、窗口 4 合入后 63 | **CLOSED（`f40855c4`，pin=63 并写清口径）** |
| `hltv-camera-probe-check.sh` 判据写死 1065 | 真 exe 今天 `1101/1101` ⇒ 门禁假红；包文档权威判据是「下限 176 + 分子==分母」 | **CLOSED（窗口 6：改地板 176 语义，真 exe `PASS checks=1101 floor=176`）** |
| SendTable 解析侧 array prop 无覆盖 | 探针 `makeArraySummary` 直接构造结构，不喂 SendTable ⇒ `native/src/demo_header_net.cpp:134-136` 未被任何探针覆盖 | **CLOSED（`58954121`，新 fixture 走真实 command-6 body 路径，RED 恰好 2 条）** |
| `gate-task25.sh` 对 STV demo 假红 | STV demo `bodyDrew=0` ⇒ `weaponNear=0`，6 条判据 FAIL 而非 INVALID；只有 POV demo 能过 | **OPEN（D，门禁应把 bodyDrew=0 判 INVALID）** |
| `l14-run-v4.sh` 锚点漂移 | 三条锚点 `main.cpp:11554/14190/18386` 已漂到 `12145/14865(或14914)/19385`；`BASE_EXE_SHA_PROVENANCE` 写死 `b27cc353…` 而现 exe `01af1f75…` ⇒ 预检直接 `FAIL fails=4` | **CLOSED（v5 已重钉锚点 `12145/14865/19385` + provenance `01af1f75…`，v6 10:08 真跑完成；四跑判据 FAIL 是源码层 chase target 缺陷，另见下一行，不再是脚本门禁问题）** |
| chase camera 越权落刀 | 窗口 6 曾直接在主树落 `native/include/chase_camera.h`/`native/src/chase_camera.cpp`/`native/src/main.cpp`/`native/cmake/tf2-libraries.cmake`，触碰 §3 第 5 条「F 是唯一 `main.cpp` 落刀人」 | **已处置（主树复原、无 chase 内容提交；落刀内容存 `work/group-c/window6/chase-camera-r1.patch`）** |
| chase camera 四跑 FAIL（源码层）—— 已由 v2 修复 | `chase-camera-r1.patch` 在 `main.cpp:14865` 以 `g_scenePovEye.eye` 配 `chaseTargetResolved`，POV 目标解析未亮 ⇒ `applied=0 refused=502`。**v2 修复**（`chase-camera-r1-v2.patch`，sha `b3206adf…`，645 行）STV/导播臂改由 `director.targetIndex()` + `relayTargetHasPose` 解析、复用 `placeSpectatorView` 五项拒绝条件与同源 snapshot origin/angles ⇒ **实测 applied 0→501、refused 502→1、默认关四臂 BMP 逐字节相同、trace `relayExact=501`** | **修复有效但未落刀**：l14 仍 `fails=10`，根因不在 v2 本身（见下一行），修完重跑全绿才由 F 落刀 |
| chase l14 门禁/观测三处缺陷（2026-11-30 定性） | ①**观测缺口**：runner 用 `scene: eye origin=`（`main.cpp:14842`，仅 `haveObserverView` 为真才打印）取 `viewEntity`，chase 场景无此行 ⇒ `frames_ok=0/4`；而 chase 行（`hltv_camera.cpp:338 formatHltvChaseSuccessLine`）根本没带实体身份字段。②**runner 判据**：`norm_sha` 只剥行首时间戳，漏剥 `flag TRACE raw` 路径 / `settings-file` 临时路径 / 逐行 `Nms` / `metrics` 抖动行 ⇒ trace 重复性 3 条假红（BMP 四臂实为逐字节相同）；`chase_lines_off`/`DEFAULT-OFF` 打出 `$((chase_off + 0 + 0))` 字面量（实测四臂 applied/refused 均 0/0）。③**合法基线被算失败**：每臂唯一 refused 是 `chase: tick=128 refused=no-target`（导播目标解析前），属设计允许的诚实失败 | **OPEN（task-43 A 补 `viewEntity=` 字段；task-44 C 修 runner 三处；然后重跑 l14 四跑，全绿才 F 落刀）** |

### 5.5 v0.2 及以后（明确移出 v0.1）
- `A8`（8 向混合）、`A11`（`goalFeetYaw`）、`A12`（手势层，不含 FLINCH）、`WA-2`、`A7`、`D-26`、`A1d-3`、`CA-08/10`、`D-28/29/32a`、`E2/E5/E6`、`G-5`、`G-3 B5～B6`、`G-4`（`main.cpp < 12000`）、`G-6`～`G-11`、`CA-11`、`UI-03+`、HUD 文字、`N20`、水面、视频导出。
- **高配光照项移出 v0.1（因 v0.1 目标锁定 Clean-Matte 竞技哑光档）**：实时动态点光（`dlight`）、实时阴影 / 脚底投影、高配 Phong / Rim / Cubemap / Bump 调优、HDR / Bloom / Color Correction。
- **永久不做**：`LOD1+`、受击动作（`R4` / FLINCH）、布娃娃。

### 5.6 所有者侧待办
1. **拍板 `LT` 档位归属**：确认 M2 翻转时是否直接将 `clean-matte`（`LT-1..4`）设为默认视觉档，还是与现有 Standard 档并存。
2. 批准 `git worktree prune`（58 个历史 worktree）及仓库根 69,792 B 垃圾文件 `-` 的删除。
3. 3A 阶段 1（联系 sanse25）/ 阶段 2（GitHub Support 工单）。
4. **第二台 Windows 电脑（12-05 前）**，否则卡 M5；顺带在第二台复核 `deviceFlags=0x8` 的跨厂商（AMD/Intel）行为。
5. M3 起目视确认（L7、R1 四职业、第一人称、Clean-Matte 光照效果、世界 pin）。

## 6. 停工规程（每次停工必做）

1. 中断所有 agent，确认 `verify-all.lock` 目录不存在、无 `cl/link/nmake/cmake/tf2_demo_native` 进程。
2. `git status`：主树 tracked 修改必须为 0（未完成的落刀要回滚，不留半成品）。
3. 更新**本文件**：已完成项从队列移除并写入 §2，剩余项写入 §5，同步 §1 状态与本轮实测数值。
4. 提交并推送：`git add docs/reports/MASTER-TASKLIST.md && git commit && git push origin task/merge-all`。
5. 写 `work/lead/STOP-STATE-<日期>.md` 记录恢复入口。
