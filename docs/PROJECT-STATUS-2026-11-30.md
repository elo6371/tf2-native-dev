# TF2 Native Demo Player — 项目现状（2026-11-30 晚间审计修订版 Asia/Shanghai）

> **修订记录（BUG-DOC-1）**：本文件原为 17:40 快照，存在四处与总任务清单自相矛盾的表述（D-95 状态、REPIN/D84-6 账目、v0.1 目标日期、`.scratch/a1d` 误删 l14 运行材料）。已按仓库内 `docs/reports/MASTER-TASKLIST.md`（2026-11-30 晚间审计修订版）逐条更正。

> 作者：lead（root agent）。本文是一次性快照，数字都标了来源；活动台账仍以 `MASTER-TASKLIST.md` 和团队任务板为准。

## 0. 一句话

一个**原生 Windows 的 TF2 demo 播放器**：C++17 / Win32 / D3D11，用 cmake NMake + cl 构建，直接从 `.dem` + VPK 解析并渲染比赛画面（自研 world/BSP/VTF/VMT 渲染管线，不依赖 TF2 客户端、不含 Remotion 或浏览器）。

| 项 | 值 |
|---|---|
| 仓库 | 私有仓库 `tf2-native-dev`，单仓多工作树 |
| 分支 / HEAD | `task/merge-all` / `84a61ed6`（2026-11-30；本次文档修订前的 HEAD，后续提交见 `git log --oneline -5`） |
| 对象库 | `D:/TF2_Native_Test/.git`（198 分支 / 255 refs，勿删） |
| 主工作树 | `D:/TF2_Native_Worktrees/t117-merge` |
| 代码规模 | `native/src/*.cpp` 108 个，`native/include/*.h` 94 个，构建产物 63 个 exe |
| 历史 | 2026-10-05 起，合并分支 1,667 提交 |
| v0.1 目标 | **2026-12-23～12-28**，判据 = `VERIFY-RELEASE=PASS steps_ok=14 steps_total=14` + 第二台机器 N29 十步走查（旧口径 `2026-12-11` 已作废） |

## 1. 现在能跑什么（能力面）

- demo 解析与双 tick 时钟、播放控制、比赛时间轴 HUD
- 相机：轨道 / 跟随 / 观察者 / 书签 / 画中画；本轮新增**追尾第三人称相机**（28ced450）
- 世界渲染：四张官方图，3D 天空盒 + 雾、VMT/VTF 材质、地形混合、灯光图与光照立方体
- 九职业模型 + 红蓝外观、第三人称动画（直立 idle/run）、武器挂手、第一人称 ViewModel
- 动态 brush（门/推车/平台）、剪影、音频、logs.tf 面板、安装升级卸载
- 逐条证据见 `D:/TF2_Native_Delivery/proven/PROVEN-CAPABILITIES.md`

## 2. 验证纪律（本项目的硬规矩）

任何改动必须同时过三关，缺一不算落地：

1. **干净构建**：`errors=0 warnings=0 exe_count=63`；构建在 lockrun 独占下进行。
2. **探针回归扫描**：全部探针对比基线，**新增回归必须为 0**（旧有失败不算新账）。
3. **默认关不变性（repin 两族）**：新功能默认关时，画面必须与改动前**逐字节相同**。两族基准目前是
   - alpha `ea5ac37e5d11f12991368ff1f82cdf1c0bbb85563afe84424cbe5202facc30b3`（colors=29883）
   - beta  `605c78ea8d891aefbcd7331dda16c27cd46239d5d0af26150003cad828a57251`（colors=26637）
   - 本轮 LT-3 / chase / LT-4 三次合入后都重跑过，**两族均 SAME**。

另有两条流程教训已经写成规矩：主机锁（hostlock）+ 验证锁（lockrun）必须由**同一层驱动脚本**持有，被调脚本一律带 `--unlocked`，否则会自锁死；被脚本按默认路径引用的临时工具必须放 `_shared/`，不能留在工作树里（曾因删树导致 repin 直接 rc=2）。

## 3. 已落地（默认关，均有提交与门禁证据）

| 线 | 内容 | 提交 |
|---|---|---|
| LT-1 | 剪影清理（clean-matte） | 已合入 |
| LT-3 | 光照扭曲运行时：flag、cbuffer z、VTF/LUT 上传、capture 行 | `63e51d80` |
| LT-4 | 光照立方体运行时：flag、cbuffer w、capture、门禁 | `426d4530` |
| R1-d | 追尾第三人称相机 + trace 诊断 | `28ced450` |
| CA-01 | 光照参数 v2 | `84162234` |
| CA-02a | 环境光探针 v4 | `82c0d390` |
| CA-02b | 插值（interp） | `6961d662` |
| CA-04 / N18 | 光照路径与 N18 修正 | `a7634b7e` |
| CA-05 / FP-6 | 第一人称 ViewModel 两段 | `a3069cc9` + `aca53da0` |
| CA-09 | 观察者光照 | `164ed156` |
| DB-2 | 动态 brush 第二批 | `306dffb7` |
| DB-3 S2 | 动态 brush 第三阶段 | `806b1e6c` |
| R1-b/c、WA-1、DB-1 | 九合一补丁联合体 | `4d9e1dae` |
| D-84 | tick 纯度修复 | `12efdb5e` |
| D-95 | 相机眼位修复（Bug S 墙钟切片 + Bug J `deviceFlags=0x8`） | `b27ca295` — **CLOSED**：空载 10/10 + 负载 10/10 零容差 PASS，两族 pin `SAME`，REPIN 取消 |
| D-84-7 | tick 纯度收尾 | `808327d6` — **CLOSED**：D84-6 替代读数 14/14，M0 完成 |

## 4. 在做 / 已落刀但未关闭

| 项 | 状态 |
|---|---|
| **LT-2** BSP worldlights | 代理 `lt2-runtime` 在跑（task-48）：lump15/54 解析、`r_worldlightmin=0.0002` 剔除、Top-4 选取、cbuffer 上传、capture 行、VMT/BSP 状态 trace 与 M1–M4 变异 |
| R1-b / R1-c / WA-1 / DB-1 | 代码已合（`4d9e1dae`），收尾与门禁账目未关 |
| CA-02b | 已合（`6961d662`），任务未关闭 |
| DB-3 → DB-4 | 账目配平与门禁重生成未完成 |

## 5. 没实现（任务板上仍是 pending）

| ID | 内容 | 任务 |
|---|---|---|
| CA-03 | 光照图按 0..4 编码 × OVERBRIGHT 2，亮部不在 1.0 截断 | task-27 |
| CA-02c | 单点插值接入（所有消费者读同一份） | task-24 |
| R1-d 收尾 | 三处 `setObserverDemoViewWorld` 挂接收敛 | task-23 |
| D-32 (a)+(c) | 抓帧确定性：同 argv 跑 10 次 bmp 必须相同 | task-21 |
| D-22 | 门禁不改写用户配置 + 显式 exe | task-20 |
| G0-1..G0-4 | `main.cpp` 拆分（选项表 / `wWinMain` / 相机挂接点 / 插值插入点） | task-16..19 |

## 6. 已知限制与 v0.2 范围

- **D-26**：拖进度条后动画从头开始（不续播）
- **D-28 / D-29**：string table 历史与动态基线
- **T96 / L8 v8c**：四臂验证 11-28 未过，已移出 v0.1
- **A8 / A11 / A12**：动画移植清单未完成项
- 蹲 / 受击动作层保持 opt-in，标注实验性（所有者决定 S4）

## 7. 系统级风险（按严重度）

1. **D-21：整链从未 PASS。** 单条门禁 PASS 不等于可发布。最近一次完整 `verify-all.sh`（11-22）是 `VERIFY=FAIL (30 steps, 1 skipped)`：29 条是机器缺输入或门禁过期，1 条真回归在第 26 步（entity pass 像素覆盖 30.5%）。v0.1 的发布判据正是这条链，仍是最高优先级缺口。
2. **LT-2 / LT-3 / LT-4 的 ON 态从未真正执行。** 合并后复核只证明默认关不变（两族 pin `SAME`）；LT-4 的暗区 1.35 提亮在 5 个 tick 上 `darkened` 全 0，两族没跑过 ON，只有单一 demo/分辨率，无目视检查；LT-3 同理只有默认关证据；LT-2 尚未进入合并流程。→ 处置：按 `tools/lt-clean-matte-gate.sh`（OFF-inert 两跑 + ON 实测触发 + 变异必红）逐臂补 ON 证据。
3. **技术债集中在 `main.cpp`。** 拆分（G0-1..4）未做，新增挂接点只能往同一个巨型文件里塞，冲突概率随并行代理数量上升。
4. **单点工具依赖。** `pin-lib.sh` 一类脚本曾只存在于某个工作树里，树一删就断链；现已收进 `_shared/`。同类教训：`.scratch/a1d` 误删过 l14 运行材料，故门禁与包装器一律纳入 `tools/` 跟踪。

> **已作废风险（原 §7 第 2 条）**：D-95 的 1-LSB 抖动「根因未定位 / 方向 A 口径待所有者书面确认」——**不再成立**。D-95 已以方向 A 收口（`b27ca295`，空载 10/10 + 负载 10/10 零容差 PASS），REPIN 与两族 golden 重生成**取消**；`D:/TF2_Native_Delivery/handoff/2026-11-28/CURRENT-BLOCKERS-2026-11-29.md` 中相关描述是 11-29 旧快照。

## 8. 磁盘与工作树（本轮清理结果）

| 项 | 之前 | 之后 |
|---|---|---|
| 工作树数量 | 63 | **5** |
| 工作树占用 | ~84 GB | 5 棵树 |
| `t117-merge/.scratch` | 9.4 GB | **709 MB** |
| `E:/tf2-work` | 27 GB | **0（已删）** |
| D: 可用 | ~13 GB | **103.7 GB（83% 已用）** |
| E: 可用 | ~129 GB | **156 GB（85% 已用）** |

合计回收约 **120 GB**。保留的 5 棵树：`D:/TF2_Native_Test`（对象库）、`t117-merge`（主树）、`TF2_Native_Animation_Integration`（创始锚点，29 MB）、`t44-lt4-r2`、`t46-lt2-r2`。

删除前做过保全：34 个脏树的 `git diff` + 未跟踪文件打包在 `work/lead/salvage-wt/`（578 MB / 103 文件）；detached 且 7 个提交不在远端的 `t114-tmpdry` 已钉成分支 `salvage/D_TF2_Native_Worktrees_t114-tmpdry`（`fa87a5d8`）。被删文件的完整清单（139,360 行，含大小）在 `work/lead/deleted-scratch-manifest.txt`。

## 9. 下一步（建议顺序）

按 `docs/reports/MASTER-TASKLIST.md` §5 Phase 1（P0 立即执行）串行推进：

1. **同步文档与回收脚本**：本文件四处矛盾已更正；`tools/lt-clean-matte-gate.sh`、`tools/l14-replay.sh` 已纳入跟踪；仓库外 `handoff/` 双写废止。
2. **LT-3 → LT-4 → LT-2 三件套门禁验收**：用 `tools/lt-clean-matte-gate.sh --mode lt3|lt4|lt2` 逐臂补 OFF-inert 两跑 + ON 实测触发 + 变异必红（缺一不得合入）。
3. **修 `chase` 参数与 `R1-d` 收尾**：`BUG-CH-1`（`minDistance=16`、`hullHalf=6`），收敛三处 `setObserverDemoViewWorld` 挂接并确认 `viewEntity`/`m_iClass` trace 齐全，重跑 l14 全绿。
4. **攻 D-21 整链绿**：补齐缺失输入、修复过期门禁、定位 entity pass 30.5% 回归，拿下首次 `VERIFY-RELEASE=PASS 14/14`。
5. 之后：`CA-02c` / `CA-03` / `R1-d` 收尾 / `D-32`，最后是 `D-22` 与 `G0` 拆分这类技术债。

## 10. 关键文件索引

| 要找什么 | 位置 |
|---|---|
| 活动台账 / 决策记录（**唯一有效**） | `docs/reports/MASTER-TASKLIST.md`（仓库内；仓库外 `D:/TF2_Native_Delivery/handoff/MASTER-TASKLIST.md` 双写已废止，仅作历史快照） |
| v0.1 范围与发布判据 | `D:/TF2_Native_Delivery/handoff/V0.1-SCOPE.md` |
| 已证明能力清单 | `D:/TF2_Native_Delivery/proven/PROVEN-CAPABILITIES.md` |
| 未证明项 | `D:/TF2_Native_Delivery/unverified/INVENTORY.md` |
| 当前难题 | `D:/TF2_Native_Delivery/handoff/2026-11-28/CURRENT-BLOCKERS-2026-11-29.md` |
| 全盘文件普查 | `D:/TF2_Native_Worktrees/t117-merge/work/lead/FILE-CENSUS.md` |
| 工作树清理报告 | `D:/TF2_Native_Worktrees/t117-merge/work/lead/WORKTREE-CLEANUP.md` |
| Clean-Matte 三件套门禁（LT-2/3/4） | `tools/lt-clean-matte-gate.sh`（已跟踪，支持 `--mode`/`--self-test`/`--unlocked`） |
| l14 重放驱动 | `tools/l14-replay.sh`（已跟踪；`BUG-DOC-1` ④ 重建） |
| 本轮合并门禁脚本 | `D:/TF2_Native_Worktrees/t117-merge/work/lead/lt{3,4}-*-gate.sh`、`chase-land-gate.sh` |
| 删除清单 | `D:/TF2_Native_Worktrees/t117-merge/work/lead/deleted-scratch-manifest.txt` |

## 11. 暂停快照（2026-11-30 17:45，所有者要求先停下）

按要求停在「清理 + 现状文档完成」这个点，**不再启动新的合并/验证动作**。

### 停下时唯一在飞的工作

| 项 | 状态 |
|---|---|
| LT-2 BSP worldlights | 代理 `lt2-runtime` 在 `D:/TF2_Native_Worktrees/t46-lt2-r2` 改代码，**尚未提交**；6 个文件 +439/−26（`bsp_map.{h,cpp}`、`native_renderer.h`、`native_renderer_frame.cpp`、`main.cpp`、`main_cli.h`），无报告产出，未过任何门禁 |

未提交改动都在工作树里，未推送、未合并，随时可以接着做。**LT-2 尚未进入合并流程**（结构检查 / 干净构建 / 探针 / repin 两族都没跑）。

### 恢复时的第一件事

1. 看 `t46-lt2-r2` 的 diff 与代理回报，判断是否够格进门禁；
2. 按 LT-3/LT-4 同一套驱动写法建 `lt2-land-gate.sh`（结构检查 → 干净构建 → 探针回归 → repin 两族 SAME）；
3. 之后按第 9 节的顺序推进；D-95 已收口（`b27ca295`，20/20 零容差 PASS），不再等待所有者口径确认，也不再阻塞任何任务。

### 已完成、无需重做的部分

- 两轮磁盘清理（约 120 GB）与工作树收敛到 5 棵；
- LT-3 / LT-4 / chase 三次合入 + 合并后复核 + repin 两族 SAME；
- **需要知道的一处代价（BUG-DOC-1 ④）**：删掉的 `.scratch/a1d` 里有 LT-1/l14 的**运行材料**（`L14-COMMAND-PACKAGE.v3.md`、`l14-run.v3.sh`、`l14-a/` 工作目录等 61 个文件，均为未跟踪），**没有 git 副本、原样不可恢复**。处置：已按 `D:/TF2_Native_Delivery/handoff/2026-11-27/L14-NEXT.md` 重建驱动层包装脚本 `tools/l14-replay.sh` 并纳入跟踪；重放以该脚本 + 外部 runner `l14-run-v2-adapted.sh`（`work/group-a/chase-fix/`）为准。
- 全盘普查 `work/lead/FILE-CENSUS.md`、清理报告 `work/lead/WORKTREE-CLEANUP.md`、删除清单 `work/lead/deleted-scratch-manifest.txt`；
- 本文档与 `MASTER_TASKLIST.md` 的同步。
