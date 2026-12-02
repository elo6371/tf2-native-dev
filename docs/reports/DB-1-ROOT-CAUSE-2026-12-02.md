# DB-1 根因与修复方案（2026-12-02，HEAD 99ea0f3a 只读实证）

> **根因（已实证）**：`native/src/demo_header_net.cpp` 的 `Vector`/`VectorXY` 解码分支没有把 `SendPropQAngles` 的 `low/high` 范围传给每个分量，`m_angRotation` 以原始 13 位整数（0..8191）进入产品，而 `resolveEntityWorldMatrix` 把它当角度（度）使用。`4096` 应为 `4096*360/8191 = 180.021975°`，产品输出 `4096`（证据：`parent_row ... 247 ... angles 0.0000,6143.0000,0.0000`；正确应为 `269.989°`）。
> 组合顺序与挂点本身正确：`[S] baseentity.cpp:5747-5765` 是 `ConcatTransforms(parent, local)`，产品 `entity_model.cpp:1095-1105` 同序；`[S] trains.h:58`/`tanktrain.cpp:40` 确认 `CFuncTrackTrain` 没有额外挂点变换。

## 1. 修复

- `native/src/demo_header_net.cpp:630-636`（Vector）与 `:638-645`（VectorXY）：构造每分量 Float schema 时补 `prop.lowValue`、`prop.highValue`、`prop.hasFloatRange`，与 CA-09 数组路径 `:664-672` 的做法一致。
- `native/tools/entity_message_fixture_probe.cpp`：新增 fixture `bitCount=13, low=0, high=360, raw=4096 -> 180.021975`，回退该范围传播必须让它变红。
- 不改 `entity_model.cpp:1056-1115` 组合与 `buildEntityModelInstanceRows`；`m_angRotation` 仍按度量值读。

## 2. 门禁契约缺陷（PASS 前必须修，二选一）

参考 oracle 只对**有父实体**出行（`D:/tmp-analyser/db1-harness/src/main.rs:267-271`），产品探针给**每个 live 实体**出行（`demo_open_probe.cpp:2682-2684,2728-2752`），比较器把产品多出的行全判失败（`db1_parent_parity.py:177-185`；product-only=1716）。
- 选项 A：探针跳过无 `m_hMoveParent` 的实体；
- 选项 B：比较器忽略 `parentIndex == "-"` 的 product-only 行。
参考契约定义「parented only」，二选一即可；不要两边都改。

## 3. 独立阻塞（角度修复后仍需归因，不是 transform 错误）

1. 早 tick 重放偏差（~80 单位，实体 244/245/246/247/250，tick 11871；同实体在 39704/79235 与参考一致）→ 归档 checkpoint/历史重放。
2. 父句柄丢失：255/510 的 `m_hMoveParent=2097151`（0x1FFFFF 无效），产品当根实体（delta 836.8/2725.9）。
3. CBeam 原点损坏：93 个 CBeam 行每 tick 带巨大原点，`79325 entity 966 max_delta=463061`。
4. 实体 654 的父 485 原点低 82（局部/父索引一致）。

归因命令（现有探针）：
```
entity_model_probe --demo <pl_upward> --tf-root <tf> --history-stats
entity_model_probe ... --props-at 11871,39704,79235 --entity 510
entity_model_probe ... --prop-candidates-at 11871,39704,79235 --entity 510 --candidate-suffix m_vecOrigin
entity_model_probe ... --prop-candidates-at ... --entity 255 --candidate-suffix m_hMoveParent
entity_model_probe ... --props-at ... --entity 323   # m_angRotation
```
若 resolved tick 是早于查询 tick 的归档 checkpoint、或所选槽 `lastWrite` 早于移动，则是重放问题；若 live state 与产品一致而与参考不符，则是解码/实体生命周期问题。

## 4. 验收

- 解码 fixture：`4096 -> 180.021975`；变异（去掉范围传播）必红。
- 角度证据：cart 323 在 tick 79235 输出 `346.243°,90.363°`，tick 39704 输出 `353.188°,196.591°`。
- 两族 pin SAME；`db1-parent-parity-check.sh` 的 product-only 结构性失败清零（按 §2 选定方案）；剩余红必须逐条归入 §3。
- 不把 §3 的阻塞混进「旋转已修」的结论里。
