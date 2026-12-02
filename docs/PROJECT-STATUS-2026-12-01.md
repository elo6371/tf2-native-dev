# TF2 Native 项目现状（2026-12-02 集成版）

> 本文件取代 `docs/PROJECT-STATUS-2026-11-30.md`、`docs/PROJECT-STATUS-2026-12-01.md` 的旧快照，以及任何仍以 `daa4ea8c` / `167f569c` 为 HEAD 的版本。仓库内 `docs/reports/MASTER-TASKLIST.md` 仍是唯一有效的任务清单。

## 0. 一句话状态

Phase 1–3 清单项已关闭，2026-12-02 第一人称/射击体验批完成集成：A13/A15/A16/A17/SET-1 五支功能分支全部合入 `task/merge-all`，由 F 统一接线 `main.cpp`（`0ba34378`），集成构建 0/0，五项门禁在集成构建上全过。主线 HEAD `4f023a64`（集成 `e9572f61` + 文档提交）；两族 pin alpha `68fc0c59…` SAME、beta `4dc4f051…`（A16 默认绘制 14 个饰品后重钉），DB-3 `.text` `eee28d30…`。剩余：门禁注册（8 新 + 13 既有）、D-21 具名 SKIP 与 `verify-release`、三项环境/输入红、A13/A15/SET-1 跟进、M2–M7 里程碑。

## 1. 仓库与 HEAD

| 项 | 实测 |
|---|---|
| 工作区 | `D:/TF2_Native_Worktrees`（D 盘） |
| 主树 / 分支 | `t117-merge` / `task/merge-all`；本文件在 `t99-status` / `task/status` |
| 本地 HEAD | `4f023a64`（文档提交后见 git log；集成构建为 `e9572f61`） |
| 远端 `origin/task/merge-all` | 含 `4f023a64`，已同步 |
| 两族 pin | alpha `68fc0c59…` SAME；beta `4dc4f051…`（colors 26990；A16 默认 14 饰品归因重钉） |
| DB-3 `.text` | `eee28d30…`（`--pin-only` PASS） |
| tracked dirty | 0 |
| 磁盘 | D: 60 GB 可用（多棵干净构建占用约 44 GB） |

## 2. 本轮已完成并合入（截至 2026-12-01 晚间：Phase 1 + D-21 输入迁移）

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

## 5. 未验证 / 待办项（2026-12-02 集成后）

1. **门禁注册**：本批的 8 个新门禁（`a8-move-blend`、`a11-foot-orientation`、`a12-gesture-layer`、`viewmodel-switch`、`bullet-tracer`、`cosmetics`、`crosshair`、`settings-panel`）尚未接入 `verify-all`/`verify-release`；`gate-registry-check` 另有 13 个既有未注册门禁需一并收口（见 `docs/GATES-UNREGISTERED.md`）。
2. **D-21 整链**：step 13（observer `NOT-OBSERVED`）与 step 28（缺 07-02 录像）是具名 SKIP，不是 PASS；自 12-01 后未整链复跑；`verify-release` 14/14 未跑（本批按 `OWNER-RULING-2026-12-02.md` 第 5 条只跑子集）。
3. **环境/输入红（既有，非集成回归）**：`quality-audit` 缺 07-02 录像；`quiet-capture --device` 依赖本机音频环境；`map-geometry-lighting-check.sh` 不在链内，复核仍指向旧二进制与仪器问题。
4. **产品跟进**：A13 只有 `c_spy_arms` 带 holster 序列，其他 arms 模型只有 draw，多数武器切枪的 holster 阶段不可见（门禁已记录）；A15 线宽/颜色/淡出为风格草案，待产品微调（默认 on 已定）；SET-1 面板尚无「重置/应用」流程，键盘导航审计未做。
5. **M2–M7**：M2 clean-matte 默认（等 Phase 1–3 全绿 + 所有者确认）、M3 基线+目视、M4/M5 第二台 Windows（12-05 前）、M6/M7 v0.1.0（12-23~28）。
6. LT-2：HDR `lump 54` 仍只做了静态实现，未在真实 HDR-only 地图实测。

## 6. 下一步顺序（2026-12-02 集成后）

1. 注册 8 个新门禁并收口 13 个既有未注册门禁，使 `gate-registry-check` 归零。
2. D-21 整链复跑（step 13/28 保持具名 SKIP），所有者放行后跑 `verify-release` 14/14。
3. 处置三项环境/输入红：补齐 07-02 录像、确认 `quiet-capture --device` 音频臂、用当前二进制复核 `map-geometry-lighting-check.sh`。
4. A13 holster 覆盖（`c_spy_arms` 之外）与 A15 风格参数定稿；SET-1「重置/应用」与键盘审计。
5. M2–M7：M2 默认档、M3 基线+目视、M4/M5 第二台 Windows（12-05 前）、M6/M7 v0.1.0（12-23~28）。

## 7. 对旧快照的纠偏

- 旧快照 HEAD `dc20a862`（11-30 17:45）已被 `c833a91d → 78e9c2c7 → 681cdddd → a05937ed → 51fe6c4f → 47e2a589 → b1f87218 → 771a2a2e → c5cf6626 → 5f27f120` 取代。
- 旧快照称 **D-95 1-LSB 抖动未定位、方向 A 待写裁决**；入库 `MASTER-TASKLIST` §3 已于 `b27ca295` 记为 **CLOSED（20/20 零容差 PASS，两族 pin SAME，REPIN 取消）**。以入库清单为准。
- 旧快照的「LT-1/LT-3/LT-4/R1-d 已落地、LT-2 待落地」已过时：LT-2 与 chase 均已合入。
- 上一版快照（HEAD `daa4ea8c` / 主线 `167f569c`）与「DB-4 BLOCKED 至 v0.2」已被 12-02 批次取代：五功能集成后 HEAD `4f023a64`，beta pin `4dc4f051…`，DB-1/DB-4 均已 CLOSED（见 §9）。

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

## 9. 2026-12-02 五功能集成（当前主线）

验证口径：五支功能分支各自锁内验证后合入 `task/merge-all`；F 统一接线 `main.cpp`（`0ba34378`），集成构建 0/0；五项门禁在集成构建上重跑 PASS。按 `OWNER-RULING-2026-12-02.md` 第 5 条，本批只跑接触文件子集，不触发整链 `verify-all`/`verify-release`。

| 项 | 提交 | 证据 |
|---|---|---|
| A13 viewmodel switch | `56cf9a1c` | `A13-VIEWMODEL-SWITCH=PASS`（tick 4842）；holster/deploy 状态机；仅 `c_spy_arms` 带 holster 序列 |
| A15 bullet tracer | `0646c9eb`（含 `8c0fdf78` 解码修复） | `A15-BULLET-TRACER=PASS`（segments 1/0，on/off 帧不同）；TE FireBullets `m_vecAngles[0]/[1]` 按两个 SendPropAngle 解码；默认 on |
| A16 player cosmetics | `69b423c5` | `A16-COSMETICS=PASS`（默认 on，off delta 6518 px）；默认多绘 14 个饰品 |
| A17 first-person crosshair | `bb734a97` | `CROSSHAIR-CHECK=PASS`（第一人称居中，四种抑制零像素） |
| SET-1 settings panel | `7373c817` | `SETTINGS-PANEL=PASS`（LIVE_SAME、四复选框热应用） |
| 统一接线 | `0ba34378` | 五功能 `main.cpp` 接线；集成构建 0/0 |
| 两族 pin | alpha `68fc0c59…` SAME；beta `b4da48ee…→4dc4f051…` | `REPIN=PASS`；colors 26937→26990，归因 A16 默认绘制 14 个 wearable |
| DB-3 `.text` | `eee28d30…` | `--pin-only` PASS |

同日更早已合入（详见 `MASTER-TASKLIST`）：A8/A11/A12 及其默认翻转、DB-1/DB-4 CLOSED、D-26/D-28/D-29、G0-1..G0-4。12-01 快照中「DB-4 BLOCKED 至 v0.2」已被 `14fe6f6a`/`c5663c09` 取代。
