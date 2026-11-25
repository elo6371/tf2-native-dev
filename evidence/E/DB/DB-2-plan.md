# DB-2 计划：--world-dynamic-brush on|off（按实体绝对 origin/angles 画 brush 子模型）

版本：v2 · 2026-11-25 21:50 · E 组（map-materials）
v2 改动：按总负责人 21:30 修正重写——画法改为直接用实体绝对 origin/angles（[S] c_baseentity.cpp:1963），不再用「实体变换 × 编译原点逆」；白名单 = [DA] 12 类 + func_respawnroomvisualizer；func_wall_toggle 不再整类拒画，按 m_fEffects 的 EF_NODRAW 决定画不画；补齐 displacement / lightmap 的 [S] 行号。
对应：V0.1-SCOPE.md §3 line 76（DB-2 行）· REFERENCE-MAP.md line 58-61
前置：DB-0（B）先证 currentEntityStates 里真有 brush 实体（后缀匹配 candidates>0）。

## 0 前置证据（开工门，lead 20:11 拍板；本节为空不得开始写产品代码）
- 开工门 = currentEntityStates 里 brush 实体 candidates>0（类名 + modelIndex 双证）。
- 开工前把 B 的 Rust 侧逐实体表（pl_upward / snakewater，tick 1200 / 6000 / 12000 + baseline）抄进本节：每图 candidates 数、命中类名、modelIndex → 「*N」对应关系、m_fEffects 是否在快照里、m_angRotation 是否联网。
- 填表要求：类名 + *N + entity index 三列可对账；缺一列即视为未过门。

## 1 验收（SCOPE line 76 原文语义）
- 默认关：世界帧逐字节不变（与旧 exe 同 tick 四帧 cmp 全等）。
- 开启：门在开门 tick 前后的位置变化 = 实体 origin 的差（误差 ≤ 1 世界单位）；静态类（func_brush 等）画法不变。
- DB-4（C）另测：暂停冻结、seek 后回位、变异（变换改恒等）必红。

## 2 源码依据

### 2.1 客户端怎么画、怎么判可见（[S]）
- game/client/c_baseentity.cpp:1936-1967 = C_BaseEntity::DrawBrushModel(bool bDrawingTranslucency, int nFlags, bool bTwoPass)：:1954 DrawBrushModelShadowDepth；:1958 mode = DBM_DRAW_ALL；:1963 'render->DrawBrushModelEx(this, (model_t*)model, GetAbsOrigin(), GetAbsAngles(), mode)'。
  → 引擎用实体自己的绝对 origin/angles 变换模型空间顶点；DB-2 照此实现，不做「减编译原点」。
- game/client/c_baseentity.cpp:1414-1427 ShouldDraw()：:1427 'return (model != 0) && !IsEffectActive(EF_NODRAW) && (index != 0);'
  → EF_NODRAW 是客户端不画 brush 的第一判据，与类名无关。
- public/const.h:288 'EF_NODRAW = 0x020, // don't draw entity'。
- game/server/baseentity.cpp:275 'SendPropInt(SENDINFO(m_fEffects), EF_MAX_BITS, SPROP_UNSIGNED)'。
  → m_fEffects 联网，录像里能看到 EF_NODRAW 位；这是 DB-2 判 toggle 可见性的数据来源。
- game/server/baseentity.cpp:187-196（GetLocalOrigin 与父链）、:265-267（发送本地 origin）、:284（m_iParentAttachment）。
- game/server/baseentity.cpp:271 'SendPropModelIndex(m_nModelIndex)'；public/dt_send.h:715-718（13 位 Int）；game/server/baseentity.cpp:3518-3552（默认 PVS 发送；只有带 EF_NODRAW 且无子实体、或模型为空时不发）。

### 2.2 位姿数据（我们这边读哪里）
- native/src/entity_model.cpp:206-268 extractTransform：:210 读 m_vecOrigin（Vector/VectorXY + 分量补全）；:217 m_angEyeAngles（玩家专用，brush 不得拿它冒充角度）；:237 m_angRotation（实体角度）。
  → DB-2 取 m_vecOrigin + m_angRotation。
- native/src/entity_model.cpp:878-933 resolveEntityWorldMatrix：:890-900 moveparent/m_hMoveParent + m_iParentAttachment；:913 'rows.positionRows[11] -= 0.1f.' 是 DB-1/A 的无源码依据项，**brush 路径不得复用**（不得走这个函数）。
- 组合方式：新增 composeSourceBrushTransform(origin, angles, hasAngles, rows[12])，角度项照 entity_model.cpp:819-834 的 m00..m22 公式（Source Z-up 直接矩阵），**不要** :837-874 的 VVD Y-up 置换、**:849-857 的 centerX/centerY/minZ 归一化**、:913 的 -0.1。
- 等价性：无父实体时 m_vecOrigin 就是绝对 origin（baseentity.cpp:187-196）；有父实体时 m_vecOrigin 是本地，按 :890-900 + :906-931 组合父链（去掉 :913），attachment>0 拒绝（:895-899），不做假。
- 角度缺失时 forbid 猜测：trace 'angles=absent'，用单位角度；不得回退 m_angEyeAngles。

### 2.3 *N → dmodel 绑定键
- engine/sv_main.cpp:2653-2659：服务器把每个子模型按 '*%i' 预缓存；实体 lump 的 model 键即 '*N'。
- game/server/baseentity.cpp:271 + public/dt_send.h:715-718：m_nModelIndex 联网。
- native/src/main.cpp:14329-14338 已有同款链路：遍历 currentEntityStates → readMapInt('m_nModelIndex') → demoNetworkSummary.modelPrecache.find → normalizeModelPath → 路径集合命中。

### 2.4 白名单 12 类的服务器实现（DB-3 用）
- func_brush: game/server/modelentities.cpp:20
- func_wall: game/server/bmodels.cpp:36
- func_wall_toggle: game/server/bmodels.cpp:91-106、:115（详见 2.5）
- func_illusionary: game/server/bmodels.cpp:376
- func_door: game/server/doors.cpp:95（CBaseDoor :104）
- func_door_rotating: game/server/doors.cpp:1342（CRotDoor）
- func_movelinear: game/server/func_movelinear.cpp:24
- func_rotating: game/server/bmodels.cpp:460（CFuncRotating）
- func_lod: game/server/func_lod.cpp:47（永远静态，见 2.6）
- func_tracktrain: game/server/trains.cpp:1233（CFuncTrackTrain :1239）
- func_breakable: game/server/func_break.cpp:136
- func_physbox: game/server/physobj.cpp:370
- 第 13 类 func_respawnroomvisualizer: game/server/tf/func_respawnroom.cpp:372（LINK）、:27（class CFuncRespawnRoomVisualizer : public CFuncBrush）、:393-400（Spawn 里 SetActive(true)）、:464-469（UpdateTransmitState = FL_EDICT_ALWAYS）、:527（SetActive 定义）。

### 2.5 func_wall_toggle 的可见性语义（v2 修正：不整类拒画）
- game/server/bmodels.cpp:89 '#define SF_WALL_START_OFF 0x0001'；:91-106 类声明。
- :117-124 Spawn：带 SF_WALL_START_OFF 时先 TurnOff()。
- :127-136 TurnOff：:134 AddSolidFlags(FSOLID_NOT_SOLID)；:135 'AddEffects( EF_NODRAW );'。
- :139-148 TurnOn：:146 RemoveSolidFlags；:147 'RemoveEffects( EF_NODRAW );'。
- :158-169 InputToggle：按 IsOn() 调 TurnOff/TurnOn。
  → 可见状态完全由 EF_NODRAW 表达，而 m_fEffects 联网（baseentity.cpp:275，const.h:288），所以演示里能判：EF_NODRAW=1 不画，=0 画。不要因为「toggle 状态未解码」整类拒画。

### 2.6 DA（Demo Analysis）交叉参照
- [DA] map.rs:35-48 VISIBLE_BRUSH_ENTITIES 十二类。
- [DA] map.rs:344-359：静态部分只按 'origin' 平移（:352-354），**不读 angles** —— 所以 DA 的静态画法不能承担动态 brush，动态部分必须以 [S] 为准。
- [DA] map.rs:363-383 displacement 地形；:528-549 leaf cube 光照；:602-609 ColorRGBExp32→float。
- [DA] map.rs:350 只画静态部分（12 类里被它按 origin 静态画）。

### 2.7 displacement 与 lightmap 数值（lead 第 2 项要求补的出处）
- [S] engine/disp_mapload.cpp:551-732 DispInfo_LoadDisplacements：:555-557 lump 大小（DISPINFO/DISP_LIGHTMAP_ALPHAS/DISP_LIGHTMAP_SAMPLE_POSITIONS）；:590-596 alphas；:598-604 sample positions；:679-682 顶点数 NUM_DISP_POWER_VERTS 来自 LUMP_DISP_VERTS；:685-688 三角数 NUM_DISP_POWER_TRIS 来自 LUMP_DISP_TRIS；:712-727 m_ActiveVerts=m_AllowedVerts（最大细分，无 LOD）→ TesselateDisplacement(:724) → SetupMeshReaders(:727) → UpdateDispBBoxes(:729)。
- [S] engine/disp_mapload.cpp:110-197 BuildDispSurfInit：:124 要求 4 个顶点；:128 BuildMSurfaceVerts；:136-140 BUMPLIGHT；:155-160 面 S/T 轴。
- [S] engine/disp_mapload.cpp:267-328 FillStaticBuffer：:289-300 Position/Normal/TangentS/T；:302-304 uv；:306-310 DISP_LMCOORDS_STAGE；:312-315 'alpha = GetAlpha(i)/255' clamp。
- [S] engine/disp_mapload.cpp:331-351 CopyMapDispData（:344 索引数组 6*(size-1)^2，size=GetSideLength()）；:1307-1319 SmoothDispSurfNormals。
- [S] 计数/绕序：public/disp_helpers.cpp:14-19 CalcMaxNumVertsAndIndices（side=(1<<power)+1、nVerts=side^2、nIndices=(side-1)^2*2*3）；public/disp_tesselate.h:18-21 InternalVertIndex；:24-41 两三角共享末点；:47-88 TesselateDisplacementNode（:59-60 注释「Starting at the bottom-left, wind clockwise」）；:94-165 四象限递归；:193-203 入口；public/disp_powerinfo.cpp:242-259 g_TesselateVerts 9 点顺时针环；engine/disp.cpp:307-325 CDispInfo::TesselateDisplacement。
- [S] engine/gl_lightmap.cpp:40 blocklights 数组；:507-514 InitLMSamples；:520-535 ComputeLightmapSize；:542-606 静态 lightstyle 累加 TexLightToLinear；:119-193 AddSingleDynamicLight；:198-321 bump dlight；:326-359 R_ComputeSurfaceBasis；:1171-1252 R_BuildLightMapGuts（:1193 InitLMSamples；:1207-1211 静态光；:1244-1248 动态光）；:1102-1133 UpdateLightmapTextures；:1294-1334 CacheAndUnloadLightmapData；:1376-1450 R_RedownloadAllLightmaps；:1471-1517 R_RenderDynamicLightmaps。
- 对本任务的两条结论：(a) 位移网格永远是 worldspawn 几何（我们这边 bsp_map.cpp:1439-1441 同语义），DB-2 不与位移共享缓冲、不改位移路径；(b) brush 面的 texCoord/lightUv 在模型空间烘焙（bsp_map.cpp:1098-1103 的 N20 注释），动态 brush 只换位置矩阵，UV 与 lightUv 一律不动。烘焙 lightmap 页属于模型，移动 brush 会拖动它的烘焙光照——这是引擎行为，DB-4 目视确认无接缝。LDR/HDR/overbright 输出变换不在 gl_lightmap.cpp，需要时另找 materialsystem/shaderapidx9 的 file:line。

## 3 现有代码落点（native，D:/TF2_Native_Worktrees/t108-materials/native）
解析侧（src/bsp_map.cpp）：
- :279-282 BspParser::parse 签名，末尾已有 'const std::vector<std::string>& extraStaticClasses' —— 新开关照此作为参数透传，不读环境变量。
- :288-292 envFlag 范式（仅用于 T105 已有开关，不用于本任务）。
- :859-880 逐 dmodel：modelClassName/modelOrigin/modelHasOrigin/modelEntityIndex；:868-875 解析实体的 model='*N' 并填 modelEntityIndex（DB-2 绑定用这个 entityIndex）。
- :881-901 brushClassIsStatic：func_brush / func_wall / func_lod / func_illusionary + --world-allow-class 追加；:884-892 注释说明 func_illusionary 是 T88 修正引入。
- :907-961 逐模型分类：:916 brushModelsTotal；:918-940 静态类 modelDrawn 与 N20 origin 计数（:925-927 func_lod 排除 origin）；:941-960 其余 push BspRefusedBrushModel（:953 moving=!(className.empty()) 只是占位语义）。
- :962-968 faceIsDrawable 只认 modelDrawn。
- :1086-1112 逐面：:1087-1092 brushFacesSkipped；:1094-1097 brushFacesDrawn；:1098-1112 faceOrigin = modelOrigin（N20：只移 POSITION，不动 uv/lightUv）。
- :1115-1140 面 flags 分类（sky / nodraw / trigger / hint / skip）。
- :1439-1441 位移网格永远 worldspawn；:1442-1466 pushTriangle；:1468-1530 T11 绕序规则（brush fan 发 (0,i+1,i)，见 :1844-1845）；:1602 写 triangle.displacement。
- bsp_map.h:189-196 BspRefusedBrushModel（entityIndex/className/modelIndex/firstFace/faceCount/moving）；:296-333 worldFaceCount/brushFaceCount、brushModelsTotal/Drawn/SkippedMoving/SkippedUnknown、brushModelsRefused、brushFacesDrawn/Skipped、brushOrigin*；:344-351 三角预算计数。

渲染侧 / 每 tick 数据：
- src/main.cpp:4410-4417 --world-allow-class 解析（同款预扫描）；:4654-4673 --world-sky-3d on|off 开关范式（on/off/非法三分支）。
- src/main.cpp:14318-14371 已有「每 tick 地图模型」通路，DB-2 动态 pass 直接复用其数据链路：:14321-14328 readMapInt（rankPropertyCandidates 后缀匹配）；:14329-14338 modelIndex→modelPrecache→normalizeModelPath；:14339 (m_fEffects & 0x20) 隐藏判法（EF_NODRAW=0x20，与 [S] const.h:288 一致）；:14345-14348 resolveEntityWorldMatrix 的拒绝路径（brush 不用它，见 2.2）；:14350-14371 EntityModelDrawInstance 组装。
- src/entity_model.cpp:206-268 extractTransform；:878-933 resolveEntityWorldMatrix（:913 -0.1 禁用）。
- src/native_renderer_world.cpp:170-171 worldVertexBuffer_/worldVertexCount_；:1111-1112 重建；:1193-1295 index 分组；:1435-1523 可见性 index（:1497-1523 MAP_WRITE_DISCARD）。
- src/native_renderer_frame.cpp:1263 hasWorldGeometry；:1516 context_->Draw(worldVertexCount_,0)。
- src/native_renderer_entity.cpp:485 setEntityModelInstances（per-instance 矩阵管线已在用）。
- PVS：src/main.cpp:14300 BspParser::leafAt；:11548 BspParser::clusterAt。
- trace 输出位置：src/main.cpp:10982-11003 displayMap.brushOrigin*/brushModels* 与 refused 行（新增 brush: dyn 行放这里）。

## 4 设计（v2）
4.1 开关：main.cpp 新增 '--world-dynamic-brush on|off'（默认 off），照 :4654-4673 形制，设置存 bool，透传到 BspParser::parse（与 :279-282 extraStaticClasses 同层，作为新形参 bool drawDynamicBrushes）；非法值计入统一 rejected 计数。
4.2 分类（DB-3 classifyBrushClass）：Static = func_brush / func_wall / func_illusionary / func_lod + --world-allow-class；Dynamic = DA 12 类去掉上面 4 类（func_wall_toggle、func_door、func_door_rotating、func_movelinear、func_rotating、func_tracktrain、func_breakable、func_physbox）+ func_respawnroomvisualizer + func_physbox_multiplayer；NoDrawClip = 47 个不可见拒绝项（DB-3 表）；其余 Unknown。
4.3 解析（开关 on）：Dynamic 组的 dmodel 不进静态世界三角形列表（:1442 pushTriangle 的目标），每 dmodel 单独记录 {dmodelIndex, class, entityIndex, firstFace, faceCount, 顶点范围, 三角形数}；顶点保持模型空间（不应用 faceOrigin）；面 flags 与 T11 绕序（:1115-1140、:1468-1530、:1844-1845）原样复用，姿态变但朝向规则不变。
4.4 每 tick 绑定：entityIndex = bsp_map.cpp:868-875 记下的 modelEntityIndex[dmodel]；用 currentEntityStates[entityIndex] 后缀匹配读 m_nModelIndex（照 main.cpp:14321-14328 的 readMapInt）；查 demoNetworkSummary.modelPrecache 得路径，必须是 '*N' 且 N == dmodel index；class 必须等于解析期类名；失败 trace 'brush: dyn bind-refused model=*N ent= class= reason=' 并计入 refusedBind。
4.5 位姿（v2 核心）：M = composeSourceBrushTransform(origin, angles)，origin/angles 取 4.4 实体的 m_vecOrigin/m_angRotation；只做 R*T，无中心归一化、无 -0.1。父链：无 m_hMoveParent 时直接用自己的值（即绝对位姿）；有父实体时按 entity_model.cpp:890-900 + :906-931 组合（去掉 :913），attachment>0 拒绝并 trace；不允许静默使用本地坐标。
4.6 VB：每个动态 dmodel 一个 D3D11 vertex/index buffer，在世界 VB 重建之后创建（native_renderer_world.cpp:1111-1112 旁）；顶点格式与世界一致（BspVertex），lightUV/uv 保持原值。
4.7 绘制与剔除：世界 opaque 之后、实体模型之前逐模型画（时机参照 native_renderer_frame.cpp:1516）：PVS 用实体 origin → leafAt(:14300) → clusterAt(:11548) 对照当前位图；frustum 用变换后 AABB；绘制 SetVertexBuffer + DrawIndexed，矩阵来自 4.5。
4.8 可见性（toggle）：EF_NODRAW 置位（m_fEffects & 0x20）时不画，仍算已绑定，trace 'hidden=1'；清位则画。不按类名整类拒画。
4.9 trace 行格式（固定字段名，C 可直接断言）：
  'brush: dyn model=*N ent=E class=C origin=x,y,z angles=p,y,r effects=0x.. hidden=0/1 draw=1/0 pvs=1/0 frustum=1/0 faces=N tris=N'
  绑定失败另行 'brush: dyn bind-refused model=*N ent=E class=C reason=...'。
4.10 默认关：4.2-4.8 全不执行，走原静态路径（faceOrigin 单 VB）；off 时 map.triangles 与当前逐字节相同，计数也不变（Dynamic 组照旧计入 skippedMoving，保持旧 trace 兼容）。

## 5 验收步骤（E 的部分；DB-4 门禁由 C）
1) off 对照：新 exe '--world-dynamic-brush off' vs HEAD 旧 exe 同 tick 四帧 cmp 全等（沿用 evidence/E/ab/world-material-ab.sh 的锁协议与 AB_LOCK_HELD）。
2) 开：pl_upward tick 1200 门的 trace origin 在开门 tick 前后变化 = 实体 origin 差（≤1 单位）；对照 A1 capture 的像素位移。
3) 静态类不变：off vs on，func_brush/func_wall/func_illusionary 的命中区域像素差 = 0。
4) toggle：若图里有 func_wall_toggle 实例，断言 effects&0x20 时 draw=0、清位时 draw=1；无实例则写 unverified，不许编。
5) 计数配平按 DB-3 §6（173 = 100 + 26 + 47 预期，实测填充）。

## 6 未决 / 风险
- DB-0 若 candidates 仍为 0：停，先查 snapshot 是否带 m_nModelIndex（另立任务），不得硬写绑定。
- m_angRotation 是否对所有动态类联网：以 DB-0 表为准；缺则 angles=absent + 单位角度，不拿 m_angEyeAngles 冒充。
- func_physbox_multiplayer 由物理移动，快照频率可能与渲染帧不同 → 位置偏差按 DB-4 测，不预先承诺 ≤1。
- 门只在 origin 上动、door_rotating 动 angles；两类都要覆盖。
- 移动 brush 拖动其烘焙 lightmap（2.7(b)），DB-4 目视无接缝。
- 每模型一个 VB 约 26 个 draw call（pl_upward 预期：14 门 + 12 可见拒绝项），性能门禁在 DB-4。
- func_lod 永远静态（:925-927），不得进动态列表。

## 7 时间表（SCOPE 11-27～12-01）
- 11-27：parse 形参 + 分类器（DB-3 同步）+ 动态组收集。
- 11-28：绑定 + composeSourceBrushTransform + per-model VB。
- 11-29：绘制/剔除/trace（含 hidden/effects 字段）。
- 11-30：验收 1)2)3)；11-30 晚给 C 提 DB-4 输入。
- 12-01：收尾交 C，附四帧 cmp、trace 摘录、配平账。
