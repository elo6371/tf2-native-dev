# task/class-icons 合入批准 + 顺带修 timeline-hud 采样偏移（所有者 2026-12-02 11:22）

## 背景
见 `docs/reports/CLASS-ICON-PATH-MISMATCH-2026-12-02.md`（根因确认+修复验证通过，PASS）。分支 `task/class-icons` @ `f3dc4190`（基于 `5a275fe2`，工作树 `t72-class-icons`）。

## 裁决：批准合入，并追加一项顺带修复

### 1. 批准：F 审阅后合入 `task/class-icons`（`f3dc4190`）到 `task/merge-all`
- 范围：`map_overview.cpp` 的 `resolveClassIcon` 四条新路径（`[S]` 出处已逐条核实）；`map-overview-check.sh`/`timeline-hud-check.sh` 的相应断言收紧；变异测试（回退验证门禁必红）。
- 落刀仍遵守既定硬规则：F 是唯一合入人与唯一 main.cpp 落刀人。

### 2. 追加批准：顺带修 `timeline-hud-check.sh:1192` 的 `chargeSec` 采样框偏移
- 现状：`usample track 1192 292 55 3` 这条硬编码采样框在 `chargeSec=5.5`（白条末端约 `x=1198.6`）时读到12白像素，超过断言的 `≤2`；该失败与本次class-icons改动无关（既有问题）。
- 做法：由F或材质/UI负责人另开一个独立的、职责单一的改动（只改这一条采样框的像素偏移，不夹带在class-icons分支里），按项目硬规则"先查源码/几何再写修复"的方式核实正确的采样框坐标，再提交。
- 这是一个**独立改动**，不要合并进`task/class-icons`的提交历史里——两者修复的问题性质不同（一个是资源路径缺陷，一个是门禁脚本自身的像素采样漂移），混在一起不利于日后追溯。

## 执行方式
不设固定时间点。class-icons合入在F下一个窗口即可进行,不依赖timeline-hud采样偏移修复完成；两者互相独立,可并行。

## 局限
本文件由 PM 助手写入，未提交到 git，需 F 在下一个窗口纳入版本控制，并同步更新 `docs/reports/MASTER-TASKLIST.md`（新增一条记录两项裁决及对应任务编号）。
