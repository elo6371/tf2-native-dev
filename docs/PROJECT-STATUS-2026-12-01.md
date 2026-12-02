# TF2 Native 项目现状（2026-12-02 更新版，含 12-01 夜间合入）

> 本文件取代 `docs/PROJECT-STATUS-2026-11-30.md` 与任何仍以 `dc20a862`（11-30 17:45）为 HEAD 的快照。仓库内 `docs/reports/MASTER-TASKLIST.md` 仍是唯一有效的任务清单。

## 0. 一句话状态

Phase 1–3 的清单项今晚已基本关闭：D-21 定向红项清空（step 13/28 为具名 SKIP），CA-02c 消费者接入、DB-3 收尾、G0-1 设计、失效工具退役均已合入；主线 `167f569c`。剩余工程项只有 **G0-2..G0-4**（`main.cpp` 拆分）与最终 **`verify-release`**（按所有者指示未跑），另有 DB-4（v0.2）与两个所有者侧事项。

## 1. 仓库与 HEAD

| 项 | 实测 |
|---|---|
| 工作区 | `D:/TF2_Native_Worktrees`（D 盘） |
| 主树 / 分支 | `t117-merge` / `task/merge-all` |
| 本地 HEAD | `824d9aff` |
| 远端 `origin/task/merge-all` | `824d9aff`（一致，含 105.3 MiB DB-3 基线） |
| tracked dirty | 0 |
| 磁盘 | D: 60 GB 可用（多棵干净构建占用约 44 GB） |

## 2. 本轮已完成并合入（Phase 1 + D-21 输入迁移）

| 工作流 | 提交 | 验证 |
|---|---|---|
| **LT-3** RGB lightwarp + `2.0` 不平方 + 专用 CLAMP 采样器 | `681cdddd` | 干净构建 0/0；`--mode lt3` PASS；两族 pin SAME；变异门禁红 |
| **LT-4** 删 `0.25/0.08/1.35`；VDC 连续 boost + 真 `r_lightaverage` 固定 dt；双开关 mask 解耦 | `a05937ed` | `--mode lt4 --tick 30000 --smooth-tick 64161` PASS；变异红；两族 SAME |
| **LT-2** lump 15/54 回退 + `.hlsl` Top-4 + `--worldlights-bsp` | `47e2a589` | `--mode lt2` PASS；两族 SAME；`cap 4→0` 门禁红 |
| **chase** c_baseplayer 16/96/6/48 + hull trace + `applyDiagnosticView` 收敛 | `b1f87218` | l14 四跑 PASS（501 applied、0 hard cap、0 fast、class/traced 501）；两族 SAME |
| 任务清单 Phase 1 收口 | `771a2a2e` | 文档 |
| **D-21 输入迁移**：step 14 重钉 entity 2、step 29 选行、step 28 保持 SKIP | `c5cf6626` | step 14 锁内 **PASS 24 断言 + 变异 2/2 抓住**；step 26 **PASS 非回归** |
| 文档 | `5f27f120` | 文档 |

## 3. D-21 整链最新实测

| 步 | 结论 | 证据 |
|---|---|---|
| step 26 entity pass 30.5% | **非回归，PASS** | mask 35.16% 主要为静态道具；身份像素 8584，动画移动 63.78%，scenery 0.00% |
| step 14 slot freshness | **PASS（已重钉）** | cp_sultry entity 2（非本地玩家）；24 断言；`chosenStale=0 worstAge=335`；`MUTATION-CAUGHT=PASS 2/2` |
| step 28 world geometry | **NOT-VIABLE，保持 SKIP** | 替换录音有 98% 几何，但 `unexplained=341`、sky reach 21% vs ≥99%、`saturated=0`、seam id `16777215` 缺失；重钉会反转「无洞」契约。`world-sky-gate` 17/17 PASS |
| step 29 material coverage | weapon 选行已修；**world 半场独立红** | `<none>` 是 trace 选行 bug（已修，pin 仍 0/0/≥2）；world 半场 `control 141 vs 64`、`+252`、face-trace 0/0 与换 demo 无关 |
| 输入迁移 | 已参数化 | 替换 POV `/e/demo测试/cp_sultry_b8a/POV/autorecord_2026-06-16_21-42-44.dem`（`e040fcb9…`）；`verify-all` 统一注入，step 28 走 SKIP |

## 4. 隔离分支合入状态（22:40 刷新，替换旧「未合入」表）

| 分支 | 提交 | 内容 | 状态 |
|---|---|---|---|
| `task/ca02c` | `51952516`（核心）+ `42192c7f`（接入） | 单点插值：P0 行读取器对等 + fractional tick + bracket + 写回；默认关 | **CLOSED**：OFF 两族 SAME；ON 可见玩家帧 `b7bb34e8…` ≠ OFF `60ad1620…`；变异 M1 `52f566c3…` 偏离基线；探针 54/146、CA-02b 门禁 PASS |
| `task/ca03` | `5845d4b5` | 光图 Gamma×OVERBRIGHT 2.0（CPU + HLSL + CLI + `lightmapFeatures.z` 开关） | **CLOSED**：门禁 PASS、两族 pin SAME、变异红、合入后复现 |
| `task/d22` | `0b1970c3` + `ef5ad2a3` | 7 个门禁的配置隔离修复 + trap 时序 | **CLOSED**：隔离 settings 实跑；真实 `%LOCALAPPDATA%` SHA/mtime 未变（`LIVE_SAME=yes`） |
| `task/gates` | 已合入 | WA-1 / DB-1 / CA-02b / DB-4 四门禁 + registry | WA-1/CA-02b CLOSED；DB-1 产品缺口保持红、DB-4 按 2026-12-01 15:19 裁决 BLOCKED 至 v0.2 |

## 5. 未验证 / 待证项（UNVERIFIED，22:40 更新）

1. LT-2：HDR `lump 54` 仍只做了静态实现，未在真实 HDR-only 地图实测。
2. `verify-release` 的 14/14 未跑；`verify-all` 自 18 PASS/11 红后未整链复跑（按所有者指示只跑红项，红项已逐项处置）。
3. G0-2a（capture）与 G0-2b（diagnostics）已完成并合入；G0-3（`hud_shell`）与 G0-4（`demo_session`）已完成并合入；`main.cpp` 的机械可搬部分完成，G0-5+ 需新设计文档。G0-2a 的 `quality-audit` 因缺失 07-02 录像红（缺输入）、`quiet-capture --device` 因本机音频环境红（既有），均非搬迁回归。
4. `map-geometry-lighting-check.sh` 不在链内，单跑 16 条 FAIL：复核确认全部来自旧二进制 `a4089a62`（早于 `4526902d`），且多为 11 月以来真实画面/刷模型漂移与 open-sky 2× 平涂的仪器问题；不重钉，待缺失录像恢复后复核。
5. DB-4 按 2026-12-01 15:19 裁决保持 BLOCKED 至 v0.2。
6. step 13（observer-focus）/ step 28（几何半场）为具名 SKIP，不是 PASS。

## 6. 下一步顺序（22:40 更新）

1. **G0-5+ 设计文档**（`main_cli` / `playback_loop` / `scene_frame`，按设计文档要求先过审），再做最终 `verify-release`。G0-2a/G0-2b 已按验证链完成（`FRAME-CAPTURE`、`QUIET-CAPTURE`、pins SAME、warn/identity/audit、退出摘要逐字节一致）。
2. G0-3 `hud_shell`；G0-4 `demo_session`；`main_cli`/`playback_loop`/`scene_frame` 暂缓（G0-5+，需单独裁决）。
3. 最终 `verify-all` + `verify-release`（等所有者放行）。
4. 所有者侧：第二台 Windows 机器（12-05 前）、M2 默认确认。
5. DB-4 及 DB-1 保持 v0.2。

## 7. 对旧快照的纠偏

- 旧快照 HEAD `dc20a862`（11-30 17:45）已被 `c833a91d → 78e9c2c7 → 681cdddd → a05937ed → 51fe6c4f → 47e2a589 → b1f87218 → 771a2a2e → c5cf6626 → 5f27f120` 取代。
- 旧快照称 **D-95 1-LSB 抖动未定位、方向 A 待写裁决**；入库 `MASTER-TASKLIST` §3 已于 `b27ca295` 记为 **CLOSED（20/20 零容差 PASS，两族 pin SAME，REPIN 取消）**。以入库清单为准。
- 旧快照的「LT-1/LT-3/LT-4/R1-d 已落地、LT-2 待落地」已过时：LT-2 与 chase 均已合入。

## 8. 2026-12-01 晚间合入（针对性修复 + CA-02c + DB-3 + G0-1 + 工具退役）

验证口径：按所有者指示**不再重跑整链**，只对红项/受影响门禁做锁内定向验证；两族 pin 在关键产品改动后均实测 SAME。

| 项 | 提交 | 证据 |
|---|---|---|
| D-21 红项：step 3/8/10/23–26/27 修复 | `0e166807` | step 3 fixture=100、step 8 `noDraw=3 slotRead=7`、step 10 oracle `compared=40`、step 23–26 门禁自报 158/141/313/33、step 27 拆分交接时钟 |
| step 27 进度占比度量 | `9cfb44b9` | `SPECTATE-CHECK=PASS`；瞬间切 1.000 / 单帧跳 0.957 负控仍红；移动目标 0.100 |
| step 29 control 改 `--texture-budget-mib` + N07/ff79365b 归因重钉 | `722c59c4` | control `83/58/2`；m1 基线同步；`>=1` 选择器未动 |
| `windingFacesViewer` 平面符号修复（诊断 CPU） | `4526902d` | include face-trace 28/28、distinct=1、`MATERIAL-COVERAGE=PASS`；两族 SAME |
| step 13 / step 19 具名 `NOT-OBSERVED` | `769e8203` / `45d33044` | 变异仍红；step 13/28 计具名 SKIP |
| **CA-02c 消费者接入**（P0 行读取器对等 + fractional tick + bracket + 写回；默认关） | `42192c7f` | P0 z 错配 1216→0；OFF 两族 SAME；ON `b7bb34e8…` ≠ OFF `60ad1620…`（1277 `src=lerp`）；变异 M1 `52f566c3…` 偏离基线；探针 54/146、CA-02b 门禁 PASS |
| **G0-1 设计** | `63ea0a1d` | 20,618 行盘点、模块分解、43 个变异锚点/10 个结构 grep/盲区脚本清单 |
| **失效工具退役** | `943a83ad` | LT-4 旧 harness 墓碑化并指向 `lt-clean-matte --mode lt4`；spectate m1/m6 `MUTATION-RED`；基线 PASS |
| **DB-3 收尾** | `edff967f` | 基线 45 文件/105.3 MiB 哈希全匹配入库；`BRUSH-ENTITY=PASS sections=10`；四臂零漂移；S10 4/4 红；`.text` `78919a44…→6bb88252…`（归因 32 提交） |
| **G0-2a `capture_export`** | `445fa28d` + `897864ad` | 构建 0；`FRAME-CAPTURE=PASS` + 变异 2/2；`QUIET-CAPTURE=PASS`（pinned + headless live）；m3 `capture_written/exit/bmp` 三红；两族 SAME；`WARN-GATE`/`BUILD-IDENTITY`/`AUDIT-TREE` PASS；`quality-audit` 缺 07-02 录像、`--device` 臂环境依赖（既有） |
| **G0-2b `diagnostics`** | `9d482a06` |
| **G0-3 `hud_shell`** | `c62178e4` | 构建 0；两个 exe 两族 pin SAME；warn PASS；HUD 轨迹确定性行一致（差异为变化打印行，同 exe 双跑也复现） |
| **G0-4 `demo_session`** | `824d9aff` | 构建 0；两族 pin SAME；warn PASS；启动门禁 2 红与 demo-clock A5 为既有（G0-3 对照复现），变异全抓 | 构建 0；两个 exe 两族 pin SAME；45 行退出摘要逐字节一致（掩码实时 `prog/focus`；alpha 未掩码也一致）；同 exe 双跑对照；warn PASS |
