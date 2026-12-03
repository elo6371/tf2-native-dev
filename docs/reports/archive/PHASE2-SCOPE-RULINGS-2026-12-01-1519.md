# 四项范围/口径决策（总负责人裁决，所有者 2026-12-01 15:19 授权）

## 授权说明
所有者 2026-12-01 15:19 把以下4项范围/口径决策明确授权给总负责人直接决定（"你回复编号+选择即可"），并明确区分出另外两项"只有所有者能做"（第二台 Windows 机器、M2 是否翻默认）不在本次授权范围内，继续留所有者亲自处理。

## 裁决

### 1. POV负控缺失 — 批准方案 (a)
现状：4 份钉定 demo 全是 SourceTV，`corpus-census.py:336` 的 `pov_ground_truth_violated` 负控检查（验证文件名 `autorecord_*` 的 demo 确实是 POV 流）因钉定集里没有真正的 POV demo 而永远不会触发。
裁决：**把 cp_sultry POV 正式加为第5份钉定 demo**（它已是 D-21 官方替换件），恢复该负控检查的覆盖。
理由：永久性缺失一条负控测试臂违反项目硬规则"三件套缺一不准合入"（变异测试必须红）；cp_sultry POV 已在使用中，补入钉定集边际成本低。

### 2. CA-02c 插值算术 — 批准方案 (a)，源码已核实
现状核实（总负责人直接查代码，未采信转述）：`t52-ca02c` 分支里确实存在两套不同算术——`entity_interp_view.cpp:398` 的 `interpolatedTransform` 走四元数 `quaternionSlerp`；`entity_interp.h:87-109` 的 `evaluateSinglePointInterp`/`lerpAngleDeg` 走按轴 Euler 最短弧插值。`entity_interp.h:22-31` 自己的头部注释明确标注这是"OPEN DESIGN DECISION — TWO ARITHMETIC ANSWERS, NOT YET RECONCILED"，并写明"F must pick the SINGLE answer every consumer shares"。
裁决：**CA-02c 核心复用 CA-02b 已有的四元数 slerp**，废弃/改写 `entity_interp.h` 的 Euler 路径使其等价调用 `interpolatedTransform`；对应的分支探针（`entity_interp_probe.cpp` 等）同步更新。
理由：`entity_interp_view.h:17-19` 的设计规则本身就要求角度走四元数slerp；"ONE VIEW, ONE PLACE"是 CA-02c 统一所有消费者读数的既定设计目标，两套算术并存直接违背这个目标，不是风格偏好问题。

### 3. Step 29 world半场 control budget — 批准执行
现状：control budget 注入被 `native_renderer_world.cpp:1663 atlasBudgetBytes()` 覆盖而失效；早上已核实"复用 `--texture-budget-mib`"是正确方向（不新增 `--world-atlas-budget-mb` 参数），但当时只是核实方向，未正式批准实现。
裁决：**批准现在实现**——把 `material-coverage-check.sh` 改为传 `--texture-budget-mib` 而非 sed 改写 `world_tile_atlas.h` 头文件重编译，恢复 `tiled=64 / refused=77` 的预期读数。

### 4. DB-1 / DB-4 的 v0.1 范围 — 批准方案（维持红/BLOCKED，推 v0.2）
裁决：**v0.1 保持 DB-1 红**（登记为已知产品缺口，不是伪绿）、**DB-4 维持 BLOCKED**，两者都推迟到 v0.2，不在本轮排期。

**提示（总负责人主动标注）**：本项目历史上 v0.1 范围的增减（哪些功能点进/出 v0.1）一直是所有者亲自裁决的事项（如 11-27 两次范围追加均为明确的所有者裁决）。本次总负责人按所有者本轮的明确授权直接决定，采纳的是风险最低的默认选项（维持现状、不现在排期）。如所有者希望对这条保留否决权，可随时改写本裁决；在此之前按本裁决执行。

## 执行方式
按依赖驱动，不设固定时间点，四项互相独立可并行开工。落刀仍遵守既定硬规则（main.cpp 改动唯一由 F 执行；无 [S]/[DA] 出处不批准涉及算法正确性的改动——本次第2项已核实出处，可直接执行）。

## 局限
本文件由 PM 助手写入，未提交到 git，需 F 在下一个窗口纳入版本控制，并同步更新 `docs/reports/MASTER-TASKLIST.md`。
