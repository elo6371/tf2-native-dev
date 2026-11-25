# DB-3 计划：brush 类白名单与三项账目

版本：v2 · 2026-11-25 21:50 · E 组（map-materials）
v2 改动：按总负责人 21:30 修正——func_wall_toggle 不再整类拒画，按 m_fEffects 的 EF_NODRAW 决定可见性；补 59 个不可见拒绝项的逐类表与出处；白名单口径 = [DA] 12 类 + func_respawnroomvisualizer。
对应：V0.1-SCOPE.md §3 line 77 · REFERENCE-MAP.md line 60（已读）· 配套 DB-2 计划（evidence/E/DB/DB-2-plan.md）。

## 1 验收（SCOPE line 77）
- 可见类跟着实体画（DB-2 路径）；nodraw/clip 类继续不画并写明理由。
- tools/brush-entity-check.sh 改成新账目：drawn、dynamic、refused-nodraw，三项之和配平（toggle 归 dynamic，不再单列 refused-toggle）。

## 2 白名单与出处
- [DA] map.rs:35-48 十二类：func_brush、func_wall、func_wall_toggle、func_illusionary、func_door、func_door_rotating、func_movelinear、func_rotating、func_lod、func_tracktrain、func_breakable、func_physbox。
- [DA] map.rs:344-359：DA 的静态画法只按 origin 平移、不读 angles（:352-354），故动态部分不能用 DA 当判据，以 [S] 为准。
- [S] 第 13 类 func_respawnroomvisualizer：game/server/tf/func_respawnroom.cpp:372（LINK）、:27（继承 CFuncBrush）、:393-400（Spawn→SetActive(true)）、:464-469（FL_EDICT_ALWAYS）、:527（SetActive）。
- [S] m_nModelIndex 联网与 PVS 发送：game/server/baseentity.cpp:271、:3518-3552、public/dt_send.h:715-718；'*N' 预缓存 engine/sv_main.cpp:2653-2659。
- [S] 可见性判据：game/client/c_baseentity.cpp:1414-1427（ShouldDraw 判 EF_NODRAW）；public/const.h:288（EF_NODRAW=0x020）；game/server/baseentity.cpp:275（m_fEffects 联网）。

## 3 现状（native）
- bsp_map.cpp:896-901 静态白名单只有 func_brush / func_wall / func_lod / func_illusionary（:884-892 是 T88 引入 func_illusionary 的注释）。
- bsp_map.cpp:941-960 其余全部 push BspRefusedBrushModel（bsp_map.h:189-196）并计入 brushModelsSkippedMoving / SkippedUnknown（bsp_map.h:309-312）；:953 moving=!(className.empty()) 只是占位语义，不是源码事实。
- bsp_map.h:309-333 现有计数：brushModelsTotal/Drawn/SkippedMoving/SkippedUnknown、brushFacesDrawn/Skipped、brushOrigin*。
- 现账目出处：pl_upward_f12 tick 1200 = total 173 / drawn 100 / refused 73（t117-merge/evidence/mutation/outline-m14/world-only.trace:70）；73 的类构成见 §4。

## 4 分类与逐类表

### 4.1 静态 static（画法不变，默认关也画）
| 类 | 出处 |
|---|---|
| func_brush | game/server/modelentities.cpp:20 |
| func_wall | game/server/bmodels.cpp:36 |
| func_illusionary | game/server/bmodels.cpp:376 |
| func_lod | game/server/func_lod.cpp:47（world-space 特例，bsp_map.cpp:925-927） |
+ --world-allow-class 追加项（main.cpp:4410-4417），一律按 Static 处理。

### 4.2 动态 dynamic（仅 --world-dynamic-brush on 时画；off 时按现状不画，保证默认逐字节不变）
| 类 | 出处 |
|---|---|
| func_wall_toggle | game/server/bmodels.cpp:91-106、:115、:117-124、:127-148、:158-169 |
| func_door | game/server/doors.cpp:95（CBaseDoor :104） |
| func_door_rotating | game/server/doors.cpp:1342（CRotDoor） |
| func_movelinear | game/server/func_movelinear.cpp:24 |
| func_rotating | game/server/bmodels.cpp:460 |
| func_tracktrain | game/server/trains.cpp:1233（:1239） |
| func_breakable | game/server/func_break.cpp:136 |
| func_physbox | game/server/physobj.cpp:370 |
| func_physbox_multiplayer | game/server/props.cpp:5504 |
| func_respawnroomvisualizer | game/server/tf/func_respawnroom.cpp:372、:393-400、:464-469、:527 |

func_wall_toggle 口径（v2）：TurnOff 时 AddEffects(EF_NODRAW)（bmodels.cpp:135）、TurnOn 时 RemoveEffects（:147）；m_fEffects 联网（baseentity.cpp:275，EF_NODRAW=0x020 见 const.h:288），客户端不画 EF_NODRAW 实体（c_baseentity.cpp:1427）。所以**按 m_fEffects 的 NODRAW 位决定画不画**，不整类拒画；本机已有同判法 main.cpp:14339（effects & 0x20）。

### 4.3 nodraw / clip（永不画，理由写明）
出处：brush-entity-check.sh:21-27 记录的 pl_upward tick 1200 类构成（59 个非门拒绝项 = 12 可见 + 47 不可见）：

| 类 | 数量 | 为什么永不画（[S]） |
|---|---|---|
| func_respawnroomvisualizer | 8 | 可见，已移入 4.2（视觉墙） |
| func_physbox_multiplayer | 4 | 可见物理 brush，已移入 4.2 |
| func_nobuild | 17 | CBaseTrigger 体积：func_no_build.cpp:23、:53、:86-92（Spawn→InitTrigger） |
| trigger_multiple | 10 | CBaseTrigger：triggers.cpp:929；基类 Spawn :180、InitTrigger :346 |
| func_regenerate | 8 | 触发体积：func_regenerate.cpp:15、:49-54（Spawn→InitTrigger）；可见补给柜是 associatedmodel 指向的 prop（:27） |
| func_respawnroom | 4 | 触发体积：func_respawnroom.cpp:59、:84-95（Spawn→InitTrigger :89） |
| trigger_hurt | 3 | CBaseTrigger：triggers.cpp:689 |
| func_nogrenades | 2 | func_nogrenades.cpp:12、:30-38（:34 InitTrigger、:37 AddEffects(EF_NODRAW)） |
| trigger_once | 1 | CBaseTrigger：triggers.cpp:1025 |
| trigger_capture_area | 1 | trigger_area_capture.cpp:73 |
| dispenser_touch_trigger | 1 | tf/tf_obj_dispenser.cpp:108 |

合计 59 = 12（可见→4.2）+ 47（不可见→refused-nodraw）。加 func_door 14 = 73；加 drawn 100 = 173（§3 出处）。

### 4.4 unknown
未识别类一律 refused-unknown 并在 trace 点名，不允许静默。

## 5 代码改动落点
- bsp_map.h：新增 enum class BspBrushKind { Static, Dynamic, NoDrawClip, Unknown }；新增 brushModelsDynamic、brushModelsRefusedNoDraw、brushDynamicFaces，以及 class 级 census（std::map<std::string,std::size_t>）供 trace 打印；BspRefusedBrushModel 增加 reason 枚举（NoDrawClip / Unknown）。
- bsp_map.cpp:896-901：brushClassIsStatic 换成 classifyBrushClass(name) 返回 kind（--world-allow-class 追加为 Static）。
- bsp_map.cpp:907-961：按 kind 分支：Static→modelDrawn（现状）；Dynamic→modelDrawnDynamic（仅开关开时有效）；NoDrawClip/Unknown→push BspRefusedBrushModel + reason。
- bsp_map.cpp:962-968：faceIsDrawable 同时认 modelDrawn 与（开关开时）modelDrawnDynamic。
- 开关与 DB-2 共用（--world-dynamic-brush）；默认关时 Dynamic 组行为与现状完全一致（不画、计入 skippedMoving，旧 trace 不变）。
- main.cpp:10983-11003 trace：追加 total + 各组计数 + 每类一行 + 配平恒等式。
- tools/brush-entity-check.sh：断言改为 (a) 可见类候选 >0（DB-0 已改）；(b) CFuncRespawnRoomVisualizer 出现；(c) 配平恒等式成立；(d) 开关 off→on 只改变 dynamic 组；(e) toggle 类出现时按 effects 判（不整类拒）。

## 6 账目定义（pl_upward tick 1200 预期）
Total 173 = static drawn 100 + dynamic 26（func_door 14 + 可见拒绝项 12）+ refused-nodraw 47 + refused-unknown 0。
- dynamic 26 是**开关开**时的目标；开关关时 dynamic 组照旧计入 skippedMoving（旧账 73 不变）。
- 验收：恒等式精确成立；unknown 在 trace 点名；on/off 差异只能来自 dynamic 组。
- 逐类行必须能复算 §4.3 的 47。

## 7 风险
- 白名单来自 DA 类表 + 本图 59 项实测，不是全图类普查；unknown 不可丢。
- func_wall_toggle 若所在图没有实例，可见性规则只能靠 [S] 断言（trace 里该类 0 行），验收标 unverified。
- trigger_* 面通常被编译成 SURF_NODRAW（bsp_map.cpp:1115-1140 已单独计数），类级拒画是第二道保险；不画仍是正确行为。
- func_breakable 破碎后实体消失/模型号变化：绑定失败自然不画，trace bind-refused，不算错误。
- func_physbox_multiplayer 的位姿由物理驱动，快照频率不足时位置会滞后（DB-4 测）。

## 8 时间表
与 DB-2 同步：11-27 分类器 + 计数字段；11-28 分支与 faceIsDrawable；11-29 trace/配平；11-30 check 脚本与验收；12-01 收尾。
