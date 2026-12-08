# phase2_3 代码包：批准范围裁决（所有者 2026-12-01 13:23）

## 背景
见 `docs/reports/PHASE2-3-CODE-PACK-REVIEW-2026-12-01.md` 的逐节核对。该文档七节里五节不可用（过期/重复/与当日裁决冲突），两节确认无冲突。所有者裁决：**只推进这两项，其余不碰**。

## 批准范围（仅此两项）

### 1. DB-4：动态 brush per-tick 位姿 trace（解封 `dynamic-brush-check.sh`）
- 现状确认：`main.cpp:11911` 的 `gpu: world brush dynamic model=` 只是一次性静态元数据行（entity/class/bounds），不含逐 tick 位姿，这与 `GATES-UNREGISTERED.md` 里 `dynamic-brush-check.sh` 记录的 BLOCKED 原因一致。
- 做法：在动态 brush 每帧更新循环里，`traceEnabled`（`TF2_NATIVE_TRACE` 非空）时输出标准化只读 trace 行：
  `brush: dyn tick=%d ent=%d model=*%d pos=%.2f,%.2f,%.2f ang=%.2f,%.2f,%.2f moved=%d`
  不改渲染，不改任何现有数值计算路径。
- 落刀人：F（main.cpp 唯一合入人）。
- 完成后用 `dynamic-brush-check.sh` 的产品门禁重跑，确认不再 BLOCKED。

### 2. Step 29：三角形基准数同步
- 现状确认：`material-coverage-check.sh` 里的 `242109` 已过期，T88 实测真值是 `242361`（`world-geometry-budget-check.sh:8` 已记录该真值）。
- 做法：仅把 `material-coverage-check.sh` 里引用的基准数由 `242109` 改为 `242361`，纯数值同步，不涉及任何设计或契约判断。

## 明确不采用（不要执行）
- DB-1 根因（文档方案对现有 `resolveEntityWorldMatrix` 已有的旋转矩阵合成逻辑描述有误，需按硬规则重新查 `[S]` 源码排查真实根因）。
- Step 28B 分桶脚本（继续用 `t56-step28` 分支已有的更严谨实现，不要用文档脚本替代）。
- LT-2 PVS 接入代码（需先核实 `t50-lt2-r3` 分支现状，本次不执行）。
- Step 29 新增 `--world-atlas-budget-mb` 参数（与当日早些时候"复用 `--texture-budget-mib`"的裁决矛盾）。
- CA-03/CA-02c 接入片段（`t53-ca03`/`t52-ca02c` 分支已有更完整实现，不要用文档片段覆盖）。

## 执行方式
按依赖驱动，两项互相独立、可并行开工，不等排期。DB-4 需 F 落刀；Step 29 基准数同步任何实现者都可以改，仍需过 C 的代码审查（无 `[S]` 出处要求，因为是纯数值同步不是设计判断）。

## 局限
本文件由 PM 助手写入，未提交到 git，需 F 在下一个窗口纳入版本控制。
