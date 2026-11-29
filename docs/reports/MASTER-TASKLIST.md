# TF2 Native 总任务清单（2026-11-29 18:55 停工更新版，唯一有效版本）

> **本文件是唯一有效的总任务清单**，随每次停工更新并推送 GitHub。
> 上一次修订：2026-11-29 15:25 版（`C:\Users\Administrator\Downloads\master_tasklist_2026_11_29.md`）。
> 本次更新范围：D-95 收口（S+J 根治）、CA-06/07 落刀、INCIDENT 处置、两族 pin 复测、窗口 1 门禁扫描、E 窗口 2 被中断。
> 冲突时以本文件为准。

---

## 0. 项目总览

**TF2 Native**：用 C++17 + D3D11 自主实现一个 TF2 `.dem` 演示回放器（不调用 TF2 本体、不复制 Valve 代码），
目标产物是 `tf2_demo_native.exe` —— 能解码 Source 引擎 demo 协议、重建世界几何/材质/光照、复现玩家动画与
第一/第三人称相机，并输出与参考帧逐字节可比的画面，供整链门禁与目视验收。

| 项 | 值 |
|---|---|
| 开发主库 | `git@github.com:elo6371/tf2-native-dev.git`（私有），分支 `task/merge-all` |
| 公开库 | `elo6371/tf2-demo-player-native` —— **推送 DISABLED**，直到 3A 阶段 1–2 完成 |
| 主工作树 | `D:\TF2_Native_Worktrees\t117-merge` |
| 构建 | CMake 生成器 NMake Makefiles + MSVC 14.44.35207 + SDK 10.0.26100.0（`tools/tf2-toolchain.sh`），Release `/O2 /Ob2 /DNDEBUG`、链接 `/INCREMENTAL:NO` + `/Brepro` |
| 当前 exe | `native/build-final/tf2_demo_native.exe`，3,814,912 B，SHA-256 `f2ed4073a07b56c114b45e3ad7bb7a743bf32ff0ac860b92beb39d71c8e7164f` |
| 唯一锁 | `bash /d/TF2_Native_Delivery/proven/tools/lockrun.sh <owner> -- <cmd>`（锁文件 `proven/.scratch/verify-all.lock`） |
| 交付/证据 | `D:\TF2_Native_Delivery\handoff\2026-11-28\`（88 个文件）、`D:\TF2_Native_Delivery\proven\` |

**代码优先参考的 GitHub 库（分级，严禁复制 Valve 或 GPL 代码）**

| 分级 | 代号 | 仓库 | 用途与边界 |
|---|---|---|---|
| 本项目 | 开发库 | [elo6371/tf2-native-dev](https://github.com/elo6371/tf2-native-dev) | 私有主库（`task/merge-all`）；公开库 3A 前 `DISABLED` |
| **一级权威** | `[S]` 官方 SDK | [ValveSoftware/source-sdk-2013](https://github.com/valvesoftware/source-sdk-2013) | 2025-02 官方 TF2 SDK；动画/BoneMerge/武器视角最新权威 |
| **一级权威** | `[S]` 本地树 | [OthmanAba/TeamFortress2](https://github.com/OthmanAba/TeamFortress2) → 本地 `D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src` | 2020-04-23 引擎+游戏源码快照；**C 组审 diff 的默认 `file:line` 对照树** |
| **一级对拍** | `[DA]` | [wombo14/tf2-demo-analyser](https://github.com/wombo14/tf2-demo-analyser) | Rust；BSP 碰撞/hull trace/插值语义对拍。**GPL-3.0，只对算法、不抄代码** |
| 二级协议 | Parser | [demostf/parser（Codeberg 主库）](https://codeberg.org/demostf/parser) / [GitHub 归档](https://github.com/demostf/parser) | `.dem` 事实标准解析器（v0.7.x）；核对 SendTable/Snappy/Netprop |
| 三级对拍 | `[T3-DS]` | [programmer1o1/demoscope](https://github.com/programmer1o1/demoscope) | 只用于对拍（如 X8 CSV），**不当实现依据** |
| 三级对拍 | `[T3-DL2]` | [PazerOP/DemoLib2](https://github.com/PazerOP/DemoLib2) | 只用于历史 C++ 比特流对拍，已归档，**不当依据** |
| 明确排除 | — | demostf/demo.js、Nocrex/tf2-demo-player | 前者 POV 易错已废弃；后者只是 RCON 管理器 |

**本地工作树（关键项）**

| 路径 | 分支/状态 | 用途 |
|---|---|---|
| `D:/TF2_Native_Worktrees/t117-merge` | `task/merge-all` @ `636c3d47` | **主工作树，唯一合入目标** |
| `D:/TF2_Native_Worktrees/t130-d95probe` | `task/d95-probe` @ `4b6832b7`（6 个未跟踪） | D-95 P1 探针树，含 NOT-FOR-MERGE 的 env 开关（fixed dt / device flags / depth probe） |
| `D:/TF2_Native_Worktrees/t129-d847-preclose` | `task/d847-preclose` | `pin-lib.sh`（五段式 pin 回执） |
| `D:/TF2_Native_Worktrees/t130-r1b-wire` | `task/r1b-wire` | R1-b 追尾相机接线 |
| `D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src` | 只读参照 | `[S]` 对照树 |
| `D:/TF2_Native_Worktrees/_playbook` | 只读 | 操作手册 |
| `E:/tf2-work/` | 临时区 | scratch 树/构建/exe 备份（工作区禁止 >50MB 产物） |

另有 58 个历史 worktree（`verify-all.lock` 的 `prune` 待所有者批准）。磁盘：**D: 剩 14 G（98%）**、C: 33 G、E: 143 G。

---

## 1. 当前状态（截至 2026-11-29 18:55）

| 项 | 实测值 |
|---|---|
| HEAD | `636c3d47` `fix(net): decode SPROP_NORMAL vectors per Source bit layout (CA-06/07)`，其上 `b27ca295` D-95 S+J |
| 同步 | **本地领先 origin/task/merge-all 两提交（ahead 2 / behind 0）—— 本次已推送** |
| tracked 修改 | **0** |
| 未跟踪 | 17 条状态项（`-uall` 1948），均为 build/evidence/日志 |
| **D-95（原唯一 P0）** | **已收口**。三判据全绿（见 §2） |
| D-84 | phase1 的 40/40 矩阵已被判据改判取代（见 §4），剩窗口 7 读数 |
| 状态 | **停工中**（用户 18:51 指示），无活锁、无构建进程 |

---

## 2. 本轮已完成（已从任务队列移除）

### 2.1 D-95 收口（原唯一 P0）—— CLOSED
- **Bug S（503/587 场景态分裂）根因**：抓帧期把墙钟切片喂给 `PlaybackControl::advance()`，
  且 spectator director 在帧层按墙钟推进（`native/src/main.cpp:18608` 唯一 `g_spectateDirector.update`；
  `native/src/spectate_target.cpp:70` `frameSeconds = nowSeconds - lastNow_`、`:90` `travel = kTickRate * speed * frameSeconds * 2.0`）
  ⇒ 抓帧瞬间相机停在死亡/交接 travel 中途，`scene: staticProps` 用中途 eye 做 PVS，可见静态道具数在 503/587 之间分裂。
- **Bug J（±1 LSB 翻转）根因**：D3D11 设备未禁驱动内部线程优化，运行期 worker 线程重排导致同一像素属性插值末位翻转。
  排除法证据（全部实测否证）：深度平局（5 个抖动像素 D24S8 原始 uint 8 次逐位相同）、动画采样
  （`--trace-instance-digest` 骨骼哈希 8/8 同）、图集打包（`native/src/world_tile_atlas.cpp:63` 按调用方顺序、无序容器仅去重；
  face trace `rect=3085,1029 atlas=4112x4112` 跨 run 逐字符同）。
- **落刀**：`b27ca295`（3 files +113/−4）
  - S：`kCaptureStepTicks = 128`（constexpr，抓帧期步长只由剩余 tick 与常量决定）、director 时钟改
    `captureDirectorSeconds += step / kTickRate` 累积器、非抓帧仍传 `wallSeconds`；
  - J：`Renderer::setDeterministicDeviceScheduling(bool)`，抓帧请求时加 `0x8`
    （`D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS`），trace 打 `gpu: deviceFlags=0x%x capture=%d adapter=%s`。
- **验收（零容差，20 次）**：空载 10/10 帧 `832ba8f3a92e1656`、负载 32 忙循环 10/10 同；深度 20/20 `e8d0195d4687630a`；
  `capture: overshootClamped=0` 20/20（修前恒 1）；`deviceFlags=0x8 capture=1` 20/20 每 run 一行。
- **两族注册 pin 复测 SAME**：alpha tick 64161 `ea5ac37e…`（colors 29883）、beta tick 26866 `605c78ea…`（colors 26637），
  `REPIN-TWO-FAMILIES=PASS` ⇒ **REPIN 任务取消**（无 pin 移动），两族升级为免费回归门。
- 证据文档：`D95-P1-FINDINGS-LEAD-2026-11-29.md`、`D95-FIX-DESIGN-LEAD-2026-11-29.md`、`D95-CLOSURE-EVIDENCE-LEAD-2026-11-29.md`（均在 `D:/TF2_Native_Delivery/handoff/2026-11-28/`）。

### 2.2 CA-06 / CA-07（法线向量解码）—— 落刀完成
- `636c3d47`，`native/src/demo_header_net.cpp` +42/−1。
- CA-06：`[S] engine/dt_encode.cpp:119-143` 在 `SPROP_NORMAL` 时整条向量 25 位、z = ±sqrt(1−x²−y²)；我们原实现当 3 个 Float 读 36 位、多读 11 位。
- CA-07：`[S] public/coordsize.h:27-29` `NORMAL_DENOMINATOR = (1<<11)-1` ⇒ `/2047`（原写死 `/2048.0f`）。
- 可达性实测：4 条 demo 里 `Vector ∩ SPROP_NORMAL` 只有 `DT_Sun.m_vDirection`，命中 3/4（bagel_rc13 tick 56148、bagel_rc11 26668、upward 11057），
  且全部在 instance baseline 嵌套流内 ⇒ 主流不污染。snakewater（两族 pin 的 demo）命中 0 ⇒ 落刀后两族 pin 仍 SAME。
- 原定并入 REPIN 窗口；**REPIN 取消后本项独立落刀，已闭环**。

### 2.3 INCIDENT：build-final exe 于 14:51 被未知重链 —— 已处置
- 14:51 的 `241dcf0b…`（3,814,400 B）用今天这棵树重链不出来（新 `.text` 少 1,024 B、`.rdata` 同尺寸不同内容）；
  链接确定性已证（同 object 两次 link 逐字节相同）。结论：**不可复现、无法归因，不作验收证据**。
- 旧基线 `51f8e10b…` **正式作废**；build-final 已干净重建并刷新 sidecar（`contentMethod=git-clean-v1`）。
- 文档：`work/lead/INCIDENT-build-final-exe-1451.md`；watchdog（`proven/tools/process-watch.sh`）已重建并在窗口 1 内跑 122 次 CHECK。

### 2.4 窗口 1（F）门禁扫描 —— 部分完成，pin 移动 = 零
- PASS 2：`map-material-matrix`（maps=5 rows=4 blocked=4 failed=0）、`attach-weapon-budget`（带 `--exe/--exe-sha`）。
- 非回归 3：`capture-sequence`（门禁自身缺陷：`native/tools/export_audio_mix_probe.sh` 的 PRODUCT_TUS 缺 `entity_dormant.cpp` ⇒ HEAD 必 LNK2019）、
  `lighting-semantics`（`docs/GATES-UNREGISTERED.md:54` 已登记 out-of-scope）、`material-coverage`（INPUT-BLOCKED：本机缺 POV fixture）。
- DEFERRED 6（纯时长）：outline、viewmodel-presentation（全量约 60 min）、weapon-body、weapon-material、world-geometry-hole ×2。
- **结论：没有任何 pin 被 S/J 移动**（唯二跑到 pin 判据的都 PASS）。

### 2.5 窗口 2（E，db3-s2）—— 落刀完成、**两个变异未收尾**
- placement（3 files +1410/−138）+ combined（4 files +464/−44）均 apply、构建 rc=0、.text pin `78919a44…`、
  up-off/on 与 sw-off/on 两臂帧 sha 相同、反向 apply 归零、`status_roundtrip_diff_lines=0`、`rej_files_after=0`。
- **未完成**：S10 变异段报 `brush-entity-check.sh: line 340: label: unbound variable`（`set -u` 下未初始化变量）⇒ 13 条变异里至少部分未跑；
  且这两个补丁**未提交**（停工后 `git status` tracked=0，说明已被回滚或从未写入主树）。
- 证据：`work/group-e/evidence/window2-20261129/`（`window2.log`、`build.log`、`s10-standalone.sh`）。恢复时从头重跑即可。

---

## 3. 硬规则（优先于一切时间表）

1. **先找参照再写计划**：每条计划附 `[S]` 或 `[DA]` 的 `file:line`；`[T3-DS]`/`[T3-DL2]` 只作第三级对拍。无出处 C 拒审。
2. **先审代码再验证；diff 先给经理再编译**。不复制 Valve 源码。补丁 PASS 必须附一次性树的编译结果（D-82）。
3. **锁**：唯一 `lockrun.sh`；抓帧/构建/mutation/`cl /Zs` 必须持锁；纯 `git apply`/`commit` 不编译可不取锁。
   门禁脚本一律**绝对路径**（D-60）；传给产品的环境变量路径先 `cygpath -m`（D-61）；拿不到锁 `rc=2`。
4. **门禁进锁前**过 `bash -n` + `tools/gate-lint.sh` + `--self-test`。
5. **F 是唯一合入人与唯一 `main.cpp` 落刀人**；新 CLI 开关走 `wWinMain` 前预消费区 + `continue`（防 C1061）。
6. **默认关必须逐字节不变**；每臂写 `--window-size 1280x720`（客户区 1264x681）、**禁 Performance 档**、记录完整 argv 与 pre-launch settings sha；
   抓帧守卫 fail-closed（`colors=1` 判 INVALID）；**禁止写容差**。
7. `/W4` 零新警告；`evidence/` 与构建目录不提交；trace 代码写 `anim_trace.cpp`。
8. **D-90 构建闸**：`native/cmake/gen-build-stamp.cmake` §1b 会枚举 `src/ include/ third_party/ cmake/` 下未跟踪文件，名字像编译输入就 FATAL 拒绝构建
   ⇒ 带新源文件落刀必须**构建前 `git add`**。
9. **patch 判据不依赖实现**：apply 到干净树后逐文件 `cmp` SAME + `git status` 归零（本机 `diff`/`patch` 是 WinuxCmd，hunk 头会写错）。
10. 目视由所有者做，经理回填 `visual-review/`；发帖前 grep 清理本机路径；`public` 推送保持 DISABLED。

---

## 4. 里程碑

| 里程碑 | 触发条件 | 状态 |
|---|---|---|
| **M0 D-95 & D-84 收口** | D-95 收口 + D84-6 phase1 + D84-7 | **D-95 ✅**；D84-6 phase1 **改判**（见下）；剩窗口 7 |
| M1 整链摸底跑 | M0 + G0-3 + D: ≥15 G | 未开始（D: 现 14 G，**已低于阈值，需先清理**） |
| M1′ 摸底归因 | M1 跑完 | — |
| M2 统一翻默认 | DB-5 / CA-02 / CA-03 / D-33a·b / FP / WA-1 全绿 | 未开始 |
| M3 重生成基线 + D-34 强制 apply + 目视 | M2 完成 | 未开始 |
| M4 N28 冻结 | M3 目视全「是」 | 12 月中旬 |
| M5 N29 干净走查 | M4 + **第二台 Windows（所有者 12-05 前）** | 未开始 |
| M6 整链 14/14 PASS | M5 完成 | — |
| M7 v0.1.0 私有 Release | M6 完成 | **12-23～12-28** |

**D84-6 phase1 判据改判（2026-11-29 裁决）**：原 4 格 × RUNS=10 = 40 次 spd1，单跑约 1026 s ⇒ ≈11.4 h，且其 B 侧 exe
（`t128-d84-final`）不含 S/J、A/B 两格已因两边重建到同 sha 而退化。**新判据**：①速度无关性 —— 同 exe 同 tick，
spd1 与 spd32 两臂帧逐字节相同；②重复确定性 —— spd32 臂再跑 5 次全同；tick 取 64161 与 26866。
脚本 `work/group-f/tools/d846-speed-invariance.sh`（已 `bash -n` 通过）。40/40 矩阵按 `D84-6-PHASE1-DEFERRAL.md` 继续 defer，
理由写「判据已被更直接的确定性证明取代」。

---

## 5. 剩余任务队列

### 5.1 立即可做（窗口制串行，锁由 lead 派发）

| 窗口 | 组 | 任务 | 前置/要点 |
|---|---|---|---|
| 2（重跑） | E | `db3-s2` 落刀 + 修 `brush-entity-check.sh:340` 的 `label: unbound variable`（`set -u` 下 `local label` 未复制）后跑满 13 条变异 | placement → combined 顺序；构建前 `git add` |
| 3 | B | `CA-02b` v7/v8（v8 已被 F 证明纯注释改动，规范化 diff 0 行）+ `CA-02c` 产品侧 `interp:` 发射器 | 7 文件 +1362/−21，main.cpp 0 行；发射器要 main.cpp hunk（F 落） |
| 4 | D | `task-13` v3（41.8281217f / tol 1e-3）、`task-14` CA-09、`task-25` CA-04、`task-26` CA-05 测量 | 三件串行；CA-05 与 FP-6 同批 |
| 5 | A | 九补丁 `0001→0002→0003→0008→0004→0005→0006→0007→0009` | **必须 `git add -A` 后 `--3way`**（否则 `does not match index`，一行不进）；与 db3-s2 只 1 处手工并集（`bsp_map.h:613/615`、`bsp_map.cpp:2249`）；add_executable 58→61、`verify-all.sh:396` pin=61 |
| 6 | C | 6 个 DEFERRED 门禁 + 补 `entity_dormant.cpp` 进 PRODUCT_TUS + D-85 门禁装机 + `l14-run-v4` 落盘 | 进锁前过三道静态检查 |
| 7 | lead/F | D84-6 phase1 替代读数（速度无关性 + 5 次重复） | `d846-speed-invariance.sh`，约 35–40 min |

### 5.2 各组剩余队列

**A 组**：`R1-b/c` 收尾（1000 条射线逐值对拍、5 处签字项）、`WA-1`（`EF_NODRAW` + `m_iState != 2` 具名拒绝）、`R1-d`（6 处 `setObserverDemoViewWorld` 收敛，与 G0-3 合并）、`DB-1`（推车 prop 父链 3 tick 对拍）。
**B 组**：`CA-02b/c`、`A8/A11/A12` v0.2 移植清单（A12 不含 FLINCH）、`G0-4` 前的 parser 补遗。
**C 组**：随到随审、`D-85` 核查、门禁补齐（`l14-run-v4`、`CA-02d entity-interp-check.sh`、`hltv_camera_probe` 门禁）、`R1-e` 已关闭（前提不成立）。
**D 组**：`viewmodel-bob` 合入、`CA-04/05/FP-6/CА-09` 落刀、parity 同 tick 双写实测（决定 CA-05 §4 行去留）。
**E 组**：`DB-3 S2 → DB-4` 账目配平与门禁、`CA-03`（`--world-lightmap-encode linear/gamma`，默认关；线性暗部 band 0.570× → 1.000×）。
**F 组**：`G0-1a → G0-4`（`docs/G0-1-DESIGN.md` **从来不存在**，需 F 现写并作为 G0-2/3/4 的出处）、`D-22` 显式 exe、`D-32 (a)+(c)`、运维（D: 空间日报、`git worktree prune` 待批准、M1 整链）。

### 5.3 关键缺陷台账（精简）

| 编号 | 摘要 | 状态 |
|---|---|---|
| **D-95** | 相机眼位 + 1-LSB 抖动 | **CLOSED（本轮）** |
| **D-84** | 确定性总族（D84-1..5 已合、phase8 PASS） | 仅剩 phase1 替代读数（窗口 7）→ 可关 |
| D-21 / D-22 / D-32 | 整链 14/14；门禁改写用户配置；抓帧确定性 | OPEN（挡 v0.1） |
| D-34 | FP-1 三门补显式 argv | DEFERRED（M3 强制 apply） |
| D-35 | D-33 旧对比右图穿模疑点定案说明 | PENDING CLOSE（E/lead） |
| D-51 | 纹理预算下限 384 静默抬高 | OPEN（随 G0-1 修） |
| D-85 | 63000 `stale=946` 正确性 | OPEN（C） |
| D-89～D-92 | 根级脚本缺 `--quality`/`--window-size` 等 | OPEN（P2/P3） |
| `pin-lib.sh` 路径耦合 | 拷到临时目录 `--selftest` 假红 | OPEN（不阻塞） |
| **新登记** | `brush-entity-check.sh:340` `label: unbound variable`（`set -u`） | OPEN（窗口 2） |
| **新登记** | `export_audio_mix_probe.sh` PRODUCT_TUS 缺 `entity_dormant.cpp` ⇒ capture-sequence 门禁 HEAD 必红 | OPEN（窗口 6） |

### 5.4 v0.2 及以后（明确移出 v0.1）
A8（8 向混合）、A11（`goalFeetYaw`）、A12（手势层，不含 FLINCH）、WA-2、A7、D-26、A1d-3、CA-08/10、D-28/29/32a、E2/E5/E6、G-5、G-3 B5～B6、G-4（`main.cpp < 12000`）、G-6～G-11、CA-11、UI-03+、HUD 文字、N20、水面、视频导出。
**永久不做**：LOD1+、受击动作（R4/FLINCH）、布娃娃。

### 5.5 所有者侧待办
1. 批准 `git worktree prune`（58 个历史 worktree）。
2. 3A 阶段 1（联系 sanse25）/ 阶段 2（GitHub Support 工单）。
3. **第二台 Windows 电脑（12-05 前）**，否则卡 M5；顺带在第二台复核 `deviceFlags=0x8` 的跨厂商（AMD/Intel）行为。
4. M3 起目视确认（L7、R1 四职业、第一人称、世界 pin）。
5. D: 盘清理决策（现 14 G，M1 门槛 ≥15 G）。

---

## 6. 停工规程（每次停工必做）

1. 中断所有 agent，确认 `verify-all.lock` 目录不存在、无 `cl/link/nmake/cmake/tf2_demo_native` 进程。
2. `git status`：主树 tracked 修改必须为 0（未完成的落刀要回滚，不留半成品）。
3. 更新**本文件**：已完成项从队列移除并写入 §2，剩余项写入 §5，同步 §1 状态与本轮实测数值。
4. 提交并推送：`git add docs/reports/MASTER-TASKLIST.md && git commit && git push origin task/merge-all`。
5. 写 `work/lead/STOP-STATE-<日期>.md` 记录恢复入口。
