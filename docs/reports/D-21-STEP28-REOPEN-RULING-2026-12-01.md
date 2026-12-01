# D-21 Step 28 复议裁决（所有者 2026-12-01 11:47 批准重新打开）

## 背景
`docs/reports/MASTER-TASKLIST.md` §3 未验证项 #7 记录 Step 28 判 **NOT-VIABLE，保持 SKIP**：
> 替换录音有 98% 世界几何，但 `unexplained=341`、sky reach 21% vs >=99%、`saturated=0`、seam id 缺失 —— 重钉会反转"无洞"契约，故保持 SKIP；`world-sky-gate` 17/17 PASS。

复核结论（本会话，2026-12-01）：仓库内找不到比这一句更详细的调查记录，`evidence/` 下没有针对 `cp_sultry_b8a` 这次分析留下的任何产物。该裁决更像是"主动决定不追"，不是"技术上已证明走不通"。**所有者审阅后决定重新打开，按 Step A 做只读诊断。**

## 批准范围：Step A 诊断（只读，默认关，零开销）
来源文档：`world_geometry_and_material_fix_plan (1).md` §3.1 / §4 Step A（2026-12-01 599d3fe 同步版）。

1. **新增诊断结构**（`native/include/bsp_map.h` / `native/src/bsp_map.cpp`）：`BspSkippedTriangle`，仅在 `parseOptions.collectSkippedForAudit == true` 时填充；`reason` 取 `"skipped-brush" | "nodraw" | "hint-skip"`，`className` 记录具体类名。**默认关闭、零性能开销、OFF 状态逐字节不变**——这是硬性前提，不满足就不能合入。
2. 在 `cp_sultry_b8a` 的替换录音上跑这个诊断，把 341 个 `unexplained` 像素对应的面，分成四桶读数：
   - `skipped-brush`（含具体 classname，如 `func_door`）
   - `nodraw` / `hint-skip`
   - `prop_static` 遮挡
   - `true_bsp_void`（真正的几何缺失）
3. **按结果分支，不先假设结论**：
   - 若 `true_bsp_void > 0`：说明是真几何 bug，去 `bsp_map.cpp` 修几何/位移逻辑，修复必须先有 `[S]` 源码出处（`_refs/TeamFortress2/tf2_src`）才能写，不许先写代码再找依据。
   - 若 `true_bsp_void == 0`（全部落在合法动态门或静态遮挡里）：才考虑按文档 §3.3 改写 `world-geometry-hole-check.sh` 的跨地图判定契约（放宽 `cp_sultry_b8a` 的 `saturated`/接缝 ID 要求），**改写契约前必须先由所有者目视确认**（按 TF2 Native 项目的既定规则：涉及视觉判定变化的改动，证据图要直接贴在对话里，按 `【待目视】` 格式，编号问答，全部"是"才能提交）。
4. **验收红线**：OFF 态逐字节不变（新增结构不许动任何现有像素 pin）；诊断产物只做分类统计，不自动把 Step 28 判绿——转绿与否取决于 §3 的分支结果和所有者目视，不是诊断脚本自己说了算。

## 不在本次批准范围内
- Step B（Step 29 的三角形基准数同步、复用 `--texture-budget-mib`）——这两项之前已经确认是独立的真缺陷，可以并行推进，但不是本次裁决的内容，需要单独确认是否现在一起做。
- 文档里"新增 `--world-atlas-budget-mb`"这条不采纳，复用现有的 `--texture-budget-mib` 即可。

## 执行方式（按依赖驱动的就绪队列，不设固定时间点）
- **现在就可以开工**：诊断结构的编码和在 `cp_sultry_b8a` 上跑分类统计，不依赖其他任何未完成项。
- 做完诊断、拿到四桶读数后，立刻进入对应分支（真 bug 还是契约改写），不等排期。
- main.cpp 如果需要新增 CLI 开关（`--world-hole-classify` 之类）触发诊断，只能由 F 落刀、单独提交，提交信息注明 `D-21:` 或对应编号。
- 实现者：按项目分工，世界几何/材质属于 map-materials 线；审查仍按"C 先审代码再验证"的硬规则，复核必须附 `[S]` 出处才能过审。

## 本记录的局限
本文件由 PM 助手写入，**未提交到 git**（没有提交权限，提交只能由 F 执行）。请 F 或当前接手的实现者在下一个窗口把本文件加入版本控制，并同步更新 `docs/reports/MASTER-TASKLIST.md` §3 未验证项 #7，把状态从"NOT-VIABLE，保持 SKIP"改为"REOPENED，Step A 诊断中"。
