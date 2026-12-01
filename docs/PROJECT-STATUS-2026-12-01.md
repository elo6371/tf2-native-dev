# TF2 Native 项目现状（2026-12-01 10:30 实测版）

> 本文件取代 `docs/PROJECT-STATUS-2026-11-30.md` 与任何仍以 `dc20a862`（11-30 17:45）为 HEAD 的快照。仓库内 `docs/reports/MASTER-TASKLIST.md` 仍是唯一有效的任务清单。

## 0. 一句话状态

Phase 1（LT-3 / LT-4 / LT-2 / chase）已全部合入并推送；`D-21` 整链正在收口——step 26 已证非回归，step 14 已按新 POV 录音重钉并通过，step 28 经场景核对判 NOT-VIABLE 保持 SKIP；主线未跑出完整的 `VERIFY-RELEASE=PASS 14/14`。

## 1. 仓库与 HEAD

| 项 | 实测 |
|---|---|
| 工作区 | `D:/TF2_Native_Worktrees`（D 盘） |
| 主树 / 分支 | `t117-merge` / `task/merge-all` |
| 本地 HEAD | `5f27f120` |
| 远端 `origin/task/merge-all` | `5f27f120`（一致） |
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

## 4. 隔离分支上的未验证代码（已推送 GitHub，未合入）

| 分支 | 提交 | 内容 | 状态 |
|---|---|---|---|
| `task/ca02c` | `31a32aa3` | 单点插值核心 + 32 断言探针 | 已构建 64 exe，`SELFTEST=PASS 32/32`；**Euler vs CA-02b slerp 仍是 F 待决**，未接线 |
| `task/ca03` | `e031bf43` | 光图 Gamma×OVERBRIGHT 2.0（CPU + HLSL + CLI + `lightmapFeatures.z` 开关） | F 接线完成；OFF `cb21645a` 逐字节一致、ON `ee107c09` 生效、bogus exit 13；缺正式 ON 门禁 |
| `task/d22` | `ac31aa1e` | 7 个门禁的配置隔离修复 + trap 时序 | `bash -n` / lint PASS；未逐个实跑 |
| `task/gates` | `5d5126ae`（+ tail-pins 进行中） | WA-1 / DB-1 / CA-02b / DB-4 四门禁 + registry | 脚本与 self-test PASS；**pin 实跑进行中**；DB-4 因产品无 per-tick `brush: dyn` pose 行而 **blocked** |

## 5. 未验证 / 待证项（UNVERIFIED）

1. LT-2：HDR `lump 54` 仅静态实现，未在真实 HDR-only 地图实测；PVS 当前 `pvs=none`；Source 强度 clamp 2.0 近灯可能过曝。
2. LT-4：boost 像素需 `--tick 30000`；smooth 需 `--smooth-tick`；旧 `tools/lt4-ambient-*.sh` 已失效待退役。
3. chase：l14 的 view-height 项 `NOT RUN`（c_baseplayer 路径无 `vh=`/`h=`）。
4. D-21：完整 `verify-all` 30 步与 `verify-release` 仍未跑绿；step 29 world 半场、DB-3 基线/`.text` pin 需独立归因。
5. CA-02c/CA-03/D-22/gates 均未合入主线。

## 6. 下一步顺序

1. 完成 `task/gates` 的 pin 实跑（WA-1/DB-1/CA-02b）与 R1-b/c 判定；DB-4 保持 blocked。
2. CA-02c：F 决定唯一角度插值算术（Euler vs slerp）后再接线。
3. CA-03：补正式 ON 门禁（两族 OFF + ON 像素 + 变异）。
4. D-22：逐个实跑受影响的隔离门禁。
5. step 29 world 半场与 DB-3 基线归因。
6. 最终 `verify-all` + `verify-release`（D-21 收口）。

## 7. 对旧快照的纠偏

- 旧快照 HEAD `dc20a862`（11-30 17:45）已被 `c833a91d → 78e9c2c7 → 681cdddd → a05937ed → 51fe6c4f → 47e2a589 → b1f87218 → 771a2a2e → c5cf6626 → 5f27f120` 取代。
- 旧快照称 **D-95 1-LSB 抖动未定位、方向 A 待写裁决**；入库 `MASTER-TASKLIST` §3 已于 `b27ca295` 记为 **CLOSED（20/20 零容差 PASS，两族 pin SAME，REPIN 取消）**。以入库清单为准。
- 旧快照的「LT-1/LT-3/LT-4/R1-d 已落地、LT-2 待落地」已过时：LT-2 与 chase 均已合入。
