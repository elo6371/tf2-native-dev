# v0.2缓冲区回收：D-26/D-28/D-29/A8-A11-A12/DB-1/DB-4 拉回活跃范围（所有者 2026-12-02 11:39）

## 背景
原`MASTER-TASKLIST.md`§6列为v0.2排期/BLOCKED：`D-26`（拖进度条动画相位重置）、`D-28/D-29`（string table历史/动态基线登记）、`A8/A11/A12`（动画移植未完成项，蹲/受击保持opt-in）、`DB-1`（CFuncTrackTrain父级旋转不支持）、`DB-4`（动态brush无per-tick pose）。
所有者2026-12-02 11:39裁决：这六项全部拉回活跃范围，不再留在v0.2。

## DB-1、DB-4 影响核实（PM助手直接查证代码，非转述）

**DB-1**：`[S] trains.h:58`确认`CFuncTrackTrain`是Payload推车的基类（`tanktrain.cpp:40`的`CFuncTankTrain`继承它）。现有实现（`entity_model.cpp`的`resolveEntityWorldMatrix`，经本会话此前核实含旋转矩阵合成，非纯平移叠加——但`DB-1`门禁仍红说明真实根因在别处，如`CFuncTrackTrain`特有的角度约定或挂点判定）。**真实影响**：Payload类地图（`pl_`），车厢在弯道轨道上时，挂载在车厢上的实体（炸弹模型等）位置/朝向计算错误；直线轨道不受影响，弯道多的图受影响明显。重生成后仍有`paired=36 max_delta=463061`。

**DB-4**：`map_overview.cpp`的`VISIBLE_BRUSH_ENTITIES`清单含`func_door`/`func_door_rotating`/`func_movelinear`/`func_rotating`/`func_tracktrain`等。`main.cpp:11650-11696`实测确认：产品目前只在每帧打印一行静态的`gpu: world brush dynamic model=`，**没有逐tick更新这些实体的姿态**（`dynamic-brush-check.sh`门禁说明：DB-2提交是parse-only，只发出该静态行，不发`brush: dyn`每tick pose行）。**真实影响**：任何用到会动的门/电梯/吊桥的地图（如`pl_upward`电梯），这些物体在回放中固定在某个姿势（大概率地图编译时的静止位置），不跟随demo实际开关/移动状态——真实可见的视觉缺陷。

## 裁决

### 1. DB-1（父级旋转parity）— 批准拉回v0.1活跃范围
现状：产品缺口，OPEN，重生成后仍4超差+8无配对。按上述真实影响（Payload地图弯道挂载物错位），批准作为v0.1范围内任务重新排期，不再等v0.2。实现仍需遵守硬规则：先查`[S]` `CFuncTrackTrain`相关源码定位真实根因，不得凭猜测改。

### 2. DB-4（动态brush pose）— 批准拉回v0.1活跃范围
现状：BLOCKED，产品只发静态行。批准排期实现per-tick `brush: dyn`位姿trace行（此前`docs/reports/PHASE2-3-APPROVED-SCOPE-2026-12-01.md`已批准过这个方向的只读trace补丁思路，本次裁决将其从"顺带做"升级为"正式v0.1范围内任务"）。

### 3. D-28 — 批准，登记内容本身确认不用改，纳入本轮文档收口
`evidence/A/D-28` 的`[S] networkstringtable.cpp:640/695-705/726`已确认`walkStringTablePayload`对两张表走同一路径压空串，无需修改。只需同步进正式任务清单，不占实现工时。

### 4. D-29 — 批准排期，但**先做确认步骤，不跳过**
按登记文档要求：先确认`svc_PacketEntities`的`updateBaseline`位刷新的"动态baseline"（`[DA] tf-demo-parser state.rs:44`的`[Baseline; 2]`）与class-keyed instancebaseline是否真的和那13类差异无关，确认完成后才能决定是否实现。**本次裁决只批准"排期做确认"，不批准跳过确认直接实现**——所有者需在确认结果出来后再次确认是否继续。

### 5. A8/A11/A12（含蹲姿旁路）— 批准拉回v0.1活跃范围
`[S]`出处明确：`multiplayer_animstate.cpp`/`tf_playeranimstate.cpp`（登记文档`docs/DEFECT-REGISTER-A1-ANIM-2026-11-25.md:358`）。编号修正后：A8=3路/8向移动混合；A11=脚部朝向状态机（同时修B-1 aimYaw恒0的真实bug）；A12=手势层（按TE事件驱动，含FLINCH_*与手势槽）。蹲姿是这组的旁路产物（crouch/flinch pose family数据已解码，运行时未选用），随A11一起处理，不单独立项。批准按此编号排期实现。

### 6. D-26 — **暂缓，等所有者对两个子问题明确答复**
已有完整设计稿`evidence/A/D-26/D-26-DESIGN-R5-20261126.md`（R5，anim-root，状态"等裁"）。设计稿本身明确标注这是**产品语义变更**（倒退seek当前被设计为"等于新开始一次播放"，修复后变为"同tick无论正放/真实seek/倒放到达，相位必须bit-exact相同"，这会把`timeline-check.sh`的D-26行从CANNOT-RED判定翻转为CAN-RED），并列出"请lead裁的三件事"：①是否批准语义变更 ②范围（仅玩家 vs 连实体动画）。**本次裁决不代替所有者做这两个子决定**，已单独以decision card形式请所有者答复。答复后再排期（预计工作量：实现1.5-2天+门禁/证据1天，需≥3个产品运行窗口）。

## 执行方式
不设固定时间点，按依赖驱动。DB-1、DB-4、D-28、A8/A11/A12（含蹲）四项已批准，可立即进入就绪队列；D-29先排"确认"这一步；D-26暂缓等所有者答复两个子问题。

## 局限
本文件由 PM 助手写入，未提交到 git，需 F 在下一个窗口纳入版本控制，并同步更新`docs/reports/MASTER-TASKLIST.md`§3/§6（已单独执行更新，见下）。
