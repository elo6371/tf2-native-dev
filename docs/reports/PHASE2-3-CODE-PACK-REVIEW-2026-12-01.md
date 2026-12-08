# phase2_3_remaining_code_pack.md 核对结论（PM 助手，2026-12-01 13:xx）

> 核对对象：用户附带的 `phase2_3_remaining_code_pack.md`（自称对齐 `a83f36ca` 的"剩余任务完整代码实现包"，覆盖 DB-1、DB-4、Step 28B、LT-2 PVS、Step 29、CA-03+CA-02c、G0-1..G0-4）。
> 核对方法：逐节与各隔离分支/工作树（`t50-lt2-r3`、`t52-ca02c`、`t53-ca03`、`t54-d22`、`t55-gates`、`t56-step28`）里已存在的实现代码对照，不凭该文档本身的叙述下结论。

## 结论先行
**不要直接套用这份文档的代码**。七个章节里，三个章节的诊断或方案已经和当前代码库脱节、重复或自相矛盾；其余四个章节有不同程度的问题。没有一节可以原样合入。

## 逐节核对

| 节 | 文档方案 | 核对结果 | 处理建议 |
|---|---|---|---|
| 1. DB-1 父级变换 | 声称"父级链只做平移叠加，未对子实体施加父实体 3D 旋转矩阵，未组合欧拉角"，给出全新 `entity_parent_transform.h`（`sourceAngleMatrix`+`concatTransforms`+`resolveEntityWorldPose`） | **诊断与当前代码不符**。`native/src/entity_model.cpp:938-997` 的 `resolveEntityWorldMatrix` 已经对链上每一级调用 `buildEntityModelInstanceRows`（内含角度矩阵构建）并做 3×3 矩阵乘法合成（:966-993），不是纯平移叠加。DB-1 门禁仍是 OPEN（4 超差+8 无配对）说明真实根因是别的东西（可能是 `CFuncTrackTrain` 的角度约定、挂点判定或某个属性读取），不是"旋转矩阵完全缺失"。 | **不采用**。按硬规则重新排查：对照 `[S] mathlib_base.cpp`/`cbaseentity.cpp` 里 `CFuncTrackTrain` 专属的父级计算路径，而不是直接贴这段代码。 |
| 2. DB-4 per-tick brush trace | 在动态 brush 每帧更新里补一行 `brush: dyn` trace | **核实属实，可用**。现有 `main.cpp:11911` 的 `gpu: world brush dynamic model=` 确认只是一次性静态元数据行（entity/class/bounds），没有 per-tick 位姿行，和 `DB-4` 门禁 BLOCKED 的记录一致。 | 方向正确，可以作为 DB-4 解封的起点；落刀仍只能由 F 做。 |
| 3. Step 28B 四桶分类脚本 | 新写 `tools/step28-bucket-classify.py`，用 `skipped-ids.bmp`/`prop-ids.bmp` 简单颜色解码分桶 | **大幅落后于在建工作**。`t56-step28`（`task/d21-step28`）已有更严谨的实现：真实的 `native/tools/world_hole_classify_probe.cpp`、渲染器里的 `--world-geometry skipped`/`--world-prop-id` 调试视图、已提交脚本 `tools/world-hole-classify-join.py`（严格区分 UNATTRIBUTED 与猜测，id 解码字节序与渲染器写入顺序对齐），以及等 F 落刀的补丁 `docs/patches/d21-step28-idpasses.patch`。且已经实测出 cp_sultry 分类结果（664 个 skipped-brush 三角形/318 面，nodraw=0、hint-skip=0）。文档脚本的颜色解码方式和这套不一致，套用会产生不可比的结果。 | **不采用**，继续推进 `t56-step28` 上已有的分支，不要用文档脚本替代。 |
| 4. LT-2 PVS 接入 | 新增 `camCluster`+`visibleClusters` 查表逻辑 | **基础设施已更超前**。`t50-lt2-r3`（`task/lt2-r3`）的 `bsp_map.h` 已有配套 `cluster`/`clusterAt` 字段体系，比文档假设的更完整；但未确认是否已经完整接入渲染循环（文档关心的具体接线点）。 | 需要先读 `t50-lt2-r3` 当前进度再决定要不要补，不要直接拿文档代码覆盖。 |
| 5. Step 29 三项修复 | ① face-trace 0/0 查 `b1f87218` ② 三角形基准 `242109→242361` ③ 新增 `--world-atlas-budget-mb` 参数 | ②是真 bug，和今天早些时候的复核结论一致，可直接改。**③与今天的裁决矛盾**：今天的复核结论明确是"产品运行时预算由 `native_renderer_world.cpp:1663 atlasBudgetBytes()` 决定……不需要新增 `--world-atlas-budget-mb`，复用现有 `--texture-budget-mib`"，文档在这里又把新参数的方案拿回来了。 | ②直接做；③按今天的裁决，复用 `--texture-budget-mib`，不要新增参数；①仍需先 `git show b1f87218` 核实才能下结论。 |
| 6. CA-03 + CA-02c | 给出 lightmap gamma 编码与单点插值接入片段 | **两者都已有独立分支的完整实现**，比文档片段更完整：`t53-ca03` 已有 `gammaLightmapEncode`（`bsp_map.h:698+`），`t52-ca02c` 已有 `quaternionSlerp`（`animation_binding.cpp:62`）。文档描述的是"接入消费者"这一步，方向大致对，但不能拿文档自己的代码片段覆盖已有分支内容。 | 核对 `t53-ca03`/`t52-ca02c` 分支当前到哪一步，缺的是"接入"而不是"算法"，照已有分支继续，不要重新实现。 |
| 7. G0-1..G0-4 main.cpp 拆分 | 给出四阶段文件拆分表 | 确认目前确实还没人开工（未找到 `cli_options.h`/`app_bootstrap.cpp`/`camera_dispatch.cpp`/`frame_interp_dispatch.cpp`），表格本身和此前所有者批准的拆分方向一致。 | 可以作为开工参考，但文档本节没给代码，只有设计表，照旧走已批准的 G0 流程即可。 |

## 风险提示
这份文档整体像是**基于某个较早的代码快照生成**，没有对照当前仓库的实际进度（尤其是六个隔离分支里已经做完的工作）。如果直接按文档执行，会出现：
- DB-1 按错误根因打补丁，浪费一轮门禁；
- Step 28B、LT-2 PVS 两处和在建分支产生两套不一致的实现，互相冲突；
- Step 29 的参数方案和当天已经做出的裁决对着干。

## 建议处理方式
按依赖驱动，不设时间点：
1. **立即可做、无冲突**：DB-4 trace 补丁思路（F 落刀）；Step 29 的三角形基准数同步（`242109→242361`）。
2. **需要先读分支再决定要不要补**：LT-2 PVS 接入点、CA-03/CA-02c 的"接入消费者"收尾。
3. **需要重新排查，不能用文档代码**：DB-1 根因。
4. **按已批准方向推进，不用文档脚本**：Step 28B（继续 `t56-step28`）。
5. **不采用**：Step 29 的 `--world-atlas-budget-mb` 新参数方案。
