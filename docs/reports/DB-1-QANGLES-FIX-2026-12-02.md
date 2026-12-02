# DB-1 QAngles 修复验证（2026-12-02，分支 task/db1 @ 5b1d9b91）

> **状态（已更新）**：所有者裁决 A（2026-12-02）批准按归因重钉。pin 已更新（`8c8de695`：alpha `68fc0c59…` colors 29295、beta `b4da48ee…` colors 26944；驱动同步），修复已合入（`eff2c2a1`），修复后 exe 在新 pin 下 `REPIN-TWO-FAMILIES=PASS`。剩余状态类红（§3）仍未清，DB-1 尚未关闭。

## 1. 修复与证据

- `native/src/demo_header_net.cpp` Vector `:630-650` / VectorXY `:651-670`：每分量 schema 补 `flags/bitCount/lowValue/highValue/hasFloatRange`（与 CA-09 数组路径同形）。
- fixture：`entity_message_fixture_probe` **111 PASS / 0 FAIL**；Vector 13-bit/0..360/raw 4096 → `180.021975`，VectorXY raw 2048 → `90.010988`，无范围控制保持 raw 4096。
- 角度证据（`entity_model_probe --props-at 79235,39704 --entity 323`）：tick 79235 `m_angRotation=346.243439,90.362595,0`；tick 39704 `353.187653,196.591370,0`。
- 变异（回退范围传播）：fixture 2 FAIL；角度读数退回 `7878/2056`、`8036/4473`。恢复后 111/0。

## 2. 门禁对齐（选项 B）

`db1_parent_parity.py:179-191` 只豁免 `parentIndex == "-"` 的 product-only 行（有父索引的仍判失败），自测 7/7。选 B 因 `demo_open_probe --parent-rows` 同时被 `dynamic-brush-check.sh:339-348` 消费，改探针（选项 A）会破坏另一门禁。
结果：`product_only 1716 → 149`，结构性失败清零；残余 149 是有父行（玩家武器/穿戴/GUI 道具）参考未命名，属父句柄/状态分歧。

## 3. 剩余红（均非 QAngles）

1. 早 tick 重放/归档：`(11871, 244/245/246/247/250)` delta≈80；同实体在 39704/79235 正常；checkpoint 角度 269.989 vs 参考 0/180.022。
2. 无效 `m_hMoveParent=2097151`：255/510 及其子 248/256，6 条 parent_mismatch。
3. CBeam：`(79235,966)` delta 1457.566，父 863 缺失（产品自身 origin 正常）；旧 463061 签名未复现。
4. 实体 654：delta 恰 82（局部 z 592 vs 674，父 485 一致）。
5. 非 §3：cart 323 的子 319/321 delta 3292/3378，321 的 `m_angRotation` lastWrite=53856（age 25379）→ 陈旧保留属性/checkpoint。
6. unpaired 20：3×`(tick,243)` 无有限 live transform（产品无父属性，参考父 503）+ 17 参考独有。

## 4. 两族 pin（CHANGED，未改写）

- 修复 exe `52a6da18…`：alpha `68fc0c59…`（colors 29295 vs want 29883），beta `b4da48ee…`（26944 vs 26637）。
- 基线 exe（`fc41e7be` 构建，`97c5628b…`）精确复现旧 pin `ea5ac37e…`/`605c78ea…` → 变化由修复引起，非环境。

## 5. 需要拍板

- **A（推荐）**：批准按归因重钉两族 pin（`ea5ac37e…→68fc0c59…`、`605c78ea…→b4da48ee…`，颜色数一并记录），合入修复；随后继续清 §3 状态类红。
- **B**：暂不重钉，保留分支；默认帧维持旧基线，DB-1 保持未合入。
- **C**：若要求默认帧逐字节不变，则此修复只能走开关（不自然：解码正确性修复不应默认关），不推荐。

## 6. 合入前仍需

- 重钉后重跑受影响门禁（所有消费两族 pin 的门禁）；
- §3 的五类状态红逐条归因；
- 变异、fixture、build/warn 已在分支通过。

## 7. 参考重生成后的 parity 结果（2026-12-02）

- 旧参考 dump（2026-11-26，sha `4dedc9db…`）已备份为 `parents-3ticks-20261126.txt`；新 dump `2fc53ce0…`（78161 B，ticks 11871/39704/79235，entities 691/743/750）由当前 harness 生成，门禁 `REFERENCE_SHA` 与归因注释已更新（`25d67f81`）。
- 门禁结果：`paired=434 max_delta=0.180228 over=0 unpaired=8 product_only=0 parent_mismatch=0 attachment_mismatch=0 bad_rows=0`；六类旧红全清，最大差 0.18（容差 1.0）。
- 8 条 unpaired 的分类：
  - **A 类（3 条，契约分歧）**：CVGuiScreen 的父是 `CTFViewModel`（无 origin），产品 `resolveEntityWorldMatrix` 拒绝（"map model has no finite live transform"），参考回退到子实体自身 origin。需裁决：采用参考回退，还是两侧都判不可解析。
  - **B 类（3 条，实体 605）**：产品快照完全缺失（父 476 也缺），参考有；生命周期/delta-remove 分歧，待修（`demo_header_entity.cpp`）。
  - **C 类（2 条，实体 1055）**：类与部分属性在，但 `m_vecOrigin`/`moveparent` 未合并，父 8 在产品中可解析；instance-baseline 应用缺口，待修。
- B/C 已派 E-DB1-LIFE 修复；A 类等待所有者裁决。

## 8. 参考 harness 修复与最终 parity（2026-12-02）

- B 类不是产品缺口：605/476 在 wire 的显式删除列表（`[S] sv_ents_write.cpp:813-857`、`client.cpp:1313-1323`；`[DA] recording.rs:1097-1099`）。参考 harness 缺 `removed_entities` 循环，留下幽灵行；已按 `[DA]` 规则补上并重生成。
- 新 dump `ae6de58e…`（442→439 行，恰好去掉 605/476 三条幽灵行；1055 两行不变），备份 `parents-3ticks-preharnessfix-20261202.txt` 与 `main.rs.pre-removed-entities-20261202.bak`。
- 最终 parity：`paired=436 over=0 unpaired=3 product_only=0 parent_mismatch=0 attachment_mismatch=0 bad_rows=0 max_delta=0.180228`；3 条 unpaired **全部是 A 类**（CVGuiScreen/CTFViewModel，待裁决）。
- `instancebaseline-budget-check.sh` 因 C 类修复（`ef232c11`）重钉：bagel `instance_baselines 126→130`、`baseline_misses 16→0`、`baseline_applied 10035→10051`；重钉后 `INSTANCEBASELINE-BUDGET=PASS (20 assertions)`。
- 提交：`f5071e2b`（harness/ref pin）、`cf13a838`（budget pin）。

## 9. A 类裁决 A1 与 DB-1 关闭（2026-12-02）

- 所有者裁决 A1：无原点祖先按单位变换，子实体用自己的 local origin；[S] 依据 `baseentity.cpp:5750-5754`（无父时 `m_vecAbsOrigin = m_vecOrigin`，即单位变换）与 `base_viewmodel_shared.cpp:255-262`（`CBaseViewModel::SetOwner` 的 `SetParent` 被注释，viewmodel 本就不在 moveparent 链）；[DA] `world_of` 同样回退到子实体 local origin。
- 实现：`entity_model.cpp:1087-1120` 区分「请求实体无原点（仍拒绝）」与「祖先无原点（单位变换继续）」；探针自检 `ancestorOriginless` / `requestedOriginlessRefused`；门禁 3c。
- 结果：`paired=439 unpaired=0 over=0 product_only=0 parent_mismatch=0 attachment_mismatch=0 bad_rows=0 max_delta=0.180228`，`DB1-PARENT-PARITY-CHECK=PASS`；两族 pin SAME，无需重钉。
- **DB-1 关闭**（提交 `caa10d8b`）。
