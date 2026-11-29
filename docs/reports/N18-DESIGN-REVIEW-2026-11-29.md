# N18 设计稿技术评审（2026-11-29）

评审对象：`C:/Users/Administrator/Downloads/n18_bonemerge_vm_weapon_design_2026_11_29.md`（234 行）。
评审基线：`D:/TF2_Native_Worktrees/t117-merge` @ `dc20a862`（文档标注的 `d9eb85d8` 为旧快照）。
权威源码树：`D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src`。

## 总体判断
方向正确、结构完整（M1–M5 + G1–G5 正断言/负对照 + OFF-inert + 环境变量门控），可作为后续 implementation plan 的输入。但**当前不是可落刀状态**：行号大面积失效、引用的官方源码版本与本地权威树不一致、G5 表格被截断、两处数学/语义需要再核对。文档自己列的「§6 静态分析无法确定」四项确实都是真问题。

## 阻断项（落刀前必须解决）

### B1. 全部行号来自旧快照 `d9eb85d8`，与 `dc20a862` 不符（文档 §6.2 已自认）
- `viewmodel.h:17` — 当前 `native/include/viewmodel.h:17` 确为 `inline constexpr float kDefaultViewModelFov = 90.0f;` ✅ 但对「官方默认 54°」的引用是对 **TF2 编辑器默认值**，不是本项目当前值，改动会把所有 viewmodel 帧改变。
- `native_renderer_viewmodel.cpp:645-648` 与 `:969-972` — 当前两处双投影**逐字存在**：`:645 const float nearPlane = std::max(radius * 0.05f, 0.01f);`、`:647-648 XMMatrixPerspectiveFovLH(...viewModelState_.fov...)`；`:969-972 weaponNear / weaponFar / weaponProjection` 用 `viewModelWeaponState_.fov`。M2 的问题陈述成立。
- `main.cpp:15726-15732`（声称斜跑 0.707 缺陷）— **当前这几行是 T85 玩家模型来源断言**（`++playerModelChecked` / `m_nModelIndex` 候选），与 move_x/move_y 无关。真正的 pose-grid 输入在 `native/src/main.cpp:16564-16583`：`:16572 const float normalisedSpeed = std::min(1.0f, step.speed / 300.0f);`、`:16577 request.pose.moveX = normalisedSpeed * static_cast<float>(std::cos(relative));`、`:16583 request.pose.moveY = normalisedSpeed * static_cast<float>(std::sin(relative));`。**M5 的落刀锚点必须改为 16572–16583**，且这里的 `normalisedSpeed` 已经是归一化速度（除 300），设计稿的「按序列跑速 GetSequenceGroundSpeed 缩放」在现有代码里没有对应结构，需要先确认 pose-grid 采样器是否吃 per-sequence 速度。
- `model_loader.cpp:513-523` — 当前 `native/src/model_loader.cpp:510-524` 的 `poseToBone` 确实从 `off + 96` 读 12 float（`:517`），但 `ModelBone` 结构体当前**没有 flags 字段**，`:511-513` 只读 nameIndex/parent。M1 的 `flags` 新增是真的新增，不是补读。
- `entity_model.cpp:606-695` — 当前 `findPlayerWeaponInput` 在 `native/src/entity_model.cpp:612`，拒绝码表在 `:595-607`（`noPlayerEntity` / `noActiveWeaponSlot` / `emptyWeaponHandle` / `weaponPastSnapshot` / `weaponAbsent` / `noWorldModelSlot` / `worldModelIndexZero` / `worldModelIndexOutOfRange` / `worldModelNotDeclared`），**确实没有 `m_fEffects` / `m_iState` 检查**。M4 的问题陈述成立。

### B2. 「逐行核对官方 2025 版 source-sdk-2013」与本地权威树不符
- 本地 `D:/TF2_Native_Worktrees/_refs/TeamFortress2/tf2_src` 顶层是 2020-04-23 的压缩快照（`1b81dde`），**不是文档 §0 引用的 2025 版**。
- 在该树中 `game/client/viewrender.cpp` 对 `DrawViewModels|DepthRange|zNearViewmodel|zFarViewmodel|fovViewmodel` 的 grep **0 命中**；`game/shared/tf/tf_viewmodel.cpp` 对 `fovViewmodel|m_bFlipViewModels|m_nAnimationParity|m_flAspectRatio` 也 **0 命中**。所以「官方单一 CViewSetup + DepthRange(0,0.1)」这条核心设计**目前无法用本地权威树复核**，只能凭文档转述。落刀前必须拿到真正 2025 版源码或用 web_fetch 逐行核过。
- 已能从本地树核实的部分（这部分文档是对的）：`game/client/bone_merge_cache.cpp:80 m_nFollowBoneSetupMask = BONE_USED_BY_BONE_MERGE;`、`:83 Studio_BoneIndexByName(m_pFollowHdr, pOwnerBones[i].pszName())`、`:95 if ((m_pFollowHdr->boneFlags(parentBoneIndex) & BONE_USED_BY_BONE_MERGE) == 0)`、`:97 m_nFollowBoneSetupMask = BONE_USED_BY_ANYTHING;`、`:103-107 无合并骨骼则 mask=0`、`:134-145 `bWorked` 失败 → `MatrixScaleByZero(NewBone)`。M1 的 flag 回退语义与零缩放兜底**逐行成立**。
- `game/shared/tf/tf_viewmodel.cpp:130 void CTFViewModel::CalcViewModelView(CBasePlayer *owner, const Vector& eyePosition, const QAngle& eyeAngles)`、`:200 BaseClass::CalcViewModelView(owner, vecNewOrigin, vecNewAngles)`、`:233 if (pLocalPlayer && pLocalPlayer->GetObserverMode() == OBS_MODE_IN_EYE && ...)` — M2 的相机基偏移公式与 IN_EYE 判定在本地树成立。

### B3. G5 表格行被截断（文档物理损坏）
- `C:/Users/Administrator/Downloads/n18_bonemerge_vm_weapon_design_2026_11_29.md:224` 止于 ``45° 满速斜跑 \`max( | mx |``，正断言、负对照两列缺失。G5 是 M5 全部公式的唯一门禁，缺了等于这套动画改动没有验收判据。需要作者补全后重审。

## 需要作者澄清的设计问题

1. **M1 零匹配兜底与 OFF-inert 的相互作用**：文档 §2.3.3 说 `matchedCount == 0` 才回退现有 `weapon_bone`。但如果 `TF2_NATIVE_VM_BONEMERGE=1` 且匹配数 >0，第一人称手臂与枪身会从「两个不同投影」变成「同一 boneMerge 矩阵」。这需要单独一条 golden pin（当前全部 golden 都冻结，方向 A 也还没重 pin），否则 G2 的「逐字节不变」基线不存在。
2. **M5 的 `GetSequenceGroundSpeed` 缩放**：现有 `main.cpp:16572` 用固定 300 归一化，是「最快重放职业」而非 per-sequence。设计稿给的官方公式按 `flMaxSpeed = GetSequenceGroundSpeed(seq)` 缩放。本项目是否有等价的 sequence speed 表？没有的话这条公式无法照抄，需要先补数据源（这属于新的解析工作，不是改一行）。
3. **M3 `m_nAnimationParity` 的数据来源**：文档引用 demostf `allprops.txt`，但当前 `native/src` grep `m_nAnimationParity|animationParity` **0 命中**，即尚未解析。需要确认 demo 里该属性确实存在且可读，否则 G3 的正断言无法满足。
4. **环境变量门控与现有 CLI 的关系**：`_wdupenv_s` 用法在本项目已有 6 处命中，方向一致 ✅。但文档新增 6 个开关，与现有 `TF2_NATIVE_WORLD_VIEW` 等 env 的优先级/冲突矩阵没写；建议补一张表。
5. **落刀顺序**：文档 §0.5 明确「严格后置于 D-95 收口」。当前 D-95 的 1-LSB 三个单字段假设刚全被否证、方向 A 自洽验收仍 FAIL、golden pin 冻结 —— 按文档自身约束，**N18 现在不能开始落刀**。这一点请在排期上明确。

## 结论
- 可接纳为设计方向；**不可直接执行**。
- 落刀前置条件：①全文行号重锚到 `dc20a862`；②拿到真正 2025 版 source-sdk-2013 并复核 viewrender/tf_viewmodel 两处核心引用；③补全 §5 G5 表格；④M5 的 per-sequence speed 数据源给出方案；⑤D-95 与 repin 收口。
- 本评审未改任何产品源码，未取锁、未构建、未跑 exe。

## v2 回填复核（2026-11-29 14:05）

复核对象：`C:/Users/Administrator/Downloads/n18_bonemerge_vm_weapon_design_2026_11_29 (1).md`（v2，156 行，sha256 前缀 `fa4511c3…`）。

- 三项硬伤：①锚点已改到 `dc20a86`（`main.cpp:16572-16583`、`entity_model.cpp:612`、`native_renderer_viewmodel.cpp:645-648/:969-972`，其余改函数符号锚点）✅；②v2 §6 的 G5 行（:149）已无未转义竖线截断，正断言 `max(abs(mx),abs(my))>=0.99` 与两条 mutation 齐全 ✅；③v2 §0/§7 已显式区分 2025 官方 SDK 与本地 2020-04-23 快照的核对范围，且 §7.1 仍诚实标注本地零命中、M2 落刀前需核函数名 ✅。
- 四项待澄清：OFF-inert 双阶段 golden 策略（§5.2）、M5 双层速度源 `mdl`/`classTable`（§4.2.1）、M3 `m_nAnimationParity` 前置探针（§7.2）、env/CLI 优先级矩阵（§5.1）均已补齐 ✅。
- 保持冻结、G1→G5 顺序、后置于 D-95 收口的约定在 v2 §0/§5.2 保留 ✅。
- 复核边界：锚点/表格/契约文字由我逐行核对；v2 声称「2025 官方源码已逐行核实」的部分**不是我核的**（我此前只核过本地 2020 快照），M2 落刀前仍需由作者或我实际拉取 2025 版复核 `DepthRange`/`fovViewmodel`。
