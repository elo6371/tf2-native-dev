# 性能优化设计稿（2026-12-03，只读审计）

> 目标：在不改变现有画面与门禁语义的前提下，降低启动时间、每帧 CPU/GPU 开销与内存占用。
> 方法：**先测量、后修改**；每条都带 `file:line` 证据、预期效果（定性）、风险与验证探针。未测出的数字不写。

## 0. 现状关键事实（审计确认）

- 默认交互启动会跑完整分析扫描：`main.cpp:7181-7182` 在 `ShowWindow`（`:14662`）之前执行；代码注释自述资源启动 "17-20 s"（`demo_session.cpp:68`）。
- 实体插值/1.2M 行保留只在 `--entity-interp` 下启用（默认关，`main_cli.h:166`、`demo_session.cpp:123-135`）；每 tick 快照与 HUD 开销**不受此开关影响**。
- `traceFmt` 每行写+flush（`main_trace.cpp:54-80`），trace 开启会污染计时；性能测量需稀疏 checkpoint。

## 1. 快速见效（低风险，分钟到小时级）

| # | 证据 | 机制 | 预期 | 风险 | 验证 |
|---|---|---|---|---|---|
| A1 | `main_hud.cpp:2158/2286/2419/2443/2488-2495/2602-2614`；`native_renderer_frame.cpp:2819/3052` | HUD 在变化比较（`:2443`）之前就合成小地图(~1230 rect)/时间线/全屏叠加，且每帧复制 3 次、每 quad 重扩成顶点 + `Map(WRITE_DISCARD)` | 内容/相机未变时省掉大部分 HUD CPU 与上传（含 66.7Hz tick 之间的帧、暂停帧） | 低-中：变化 key 必须含相机/tick/revision | 暂停 vs 播放、HUD/小地图开/关，QPC 包 `pushFramePanels→setHudPrimitives→drawHudPass`；PIX 上传字节 |
| A2 | `native_renderer_entity.cpp:552-555/673-683/691-694/972-978` | 每实例构造 `std::string` bucket key + `to_string` 哈希；再整体拷贝进 `packed` | 去掉每实例堆分配/哈希 | 低 | ETW 堆分配计数 + QPC |
| A3 | `main.cpp:15689-15784`；`native_renderer_world.cpp:1429-1521` | 动态 brush **每 scene tick** 重建顶点并 `CreateBuffer`，无 reserve，逐三角形 hash 字符串 | 位姿未变时跳过重建；Map/Discard 复用 | 低 | PIX 资源创建事件 + QPC |
| A4 | `demo_session.cpp:96/118-119`；`native_ui.cpp:195-206`；`main_helpers.cpp:144-177` | `openDemo()` 已解析/索引，`demo_session` 再解析索引一次；`sha256File` 第三次全量读 | 省一次索引与一次全文件读 | 低 | ETW File I/O + QPC |
| A5 | `main.cpp:8541-8549`；`asset_root.cpp:143-147`；`vpk_archive.cpp:292-316`；`model_loader.cpp:1326` | 5 个 `_dir.vpk` 启动打开一次，`AssetRoot::archives()` 再开/解析一次；还解析了模型不用的 sound 档 | 约省一半 VPK 目录解析与重复 entry 内存 | 低-中：共享归档所有权 | 逐个 `VpkArchive::open` QPC；工作集 |
| A6 | `demo_session.cpp:277-287`；`model_loader.cpp:1318-1345`；`main.cpp:7861` | 启动为计数解析全部资产引用一次，`buildRenderRequests` 再解析一次 | 省一遍资产解析 | 低 | QPC/文件读计数 |
| A7 | `entity_model.cpp:67-84/251-313/897-966`；`main.cpp:16423-16497` | `extractTransform` 每实体最多 8 次全属性表扫描；2048 实体 fallback 再全扫；`classNameOf` 按值返回 string | 每 tick 一次打包字段缓存替代多次扫描 | 中：须保持 `preferCandidate` 排序与 absent/zero 语义 | QPC + ETW 采样栈；24 人 tick A/B |
| A8 | `leaf_ambient_table.h:126-140`；`native_renderer_entity.cpp:717` | 每实例线性扫描所有不同 cube，精确比较 18 floats | O(1)/O(log n) 去重 | 低 | 多 leaf cube 地图上 QPC |
| A9 | `native_renderer_frame.cpp:2888`；`hud_text.cpp:500-505/409` | 每帧对每条 HUD 文本重新 DirectWrite 整形并在互斥锁下栅格化，无布局缓存 | 缓存未变文本的整形结果 | 低 | `drawHudPass` QPC；ETW 采样 |
| A10 | `native_ui.cpp:450-482`；`main_ui.cpp:223-249` | `snapshot()` 每帧深拷贝 `recentDemos`/`motionAnalysis`，且在调用方变化判断之前 | 去掉每帧 vector/string 拷贝 | 低 | 堆分配计数；暂停 A/B |
| A11 | `main_ui.cpp:858-867`；`map_overview.cpp:372-395/561-617` | `--ui-shell` 下每帧重扫全部 2048 状态重建玩家面板（每玩家 6+ 次后缀读，`findNamed` 每次分配 string） | 按 tick+revision 缓存 | 低 | `updateUiShellPlayers` QPC |
| A12 | `world_material.cpp:781`；`main.cpp:13103-13118`；`native_renderer_world.cpp:1667-1727` | 相机 cluster 变化时 `clipWorldTrianglesByVis` 整数组深拷贝、重建索引三元组、`vector<vector<uint32>>` 分配并两次遍历 | 去掉多 MB 拷贝与整数组重建（快速移动相机时的卡顿） | 低-中：保持 `drawn+hidden==input` | `applyWorldVisClip` QPC；移动相机 p99 |
| A13 | `native_renderer_frame.cpp:2150/2188-2208` | 实体绘制两趟（不透明/混合）每段无条件设 RS/blend/depth/PS 资源与 proxy 常量 `UpdateSubresource` | 按状态分桶、跳过空 proxy 上传 | 低 | PIX 状态/绘制计数 |
| A14 | `vtf_texture.cpp:339-343/215`；`main.cpp:9514-9521` | `topMip()` 整层复制，`decodeRgba` 再分配，`boxDownscale` 再分配 | 每 VTF 少一次全尺寸拷贝 | 低 | QPC + 工作集 |
| A15 | `main.cpp:21053-21057`；全仓无 `timeBeginPeriod` | `MsgWaitForMultipleObjectsEx` 整数毫秒超时（`ceil(8.33)=9`），受默认 15.6ms 系统定时器影响 | 去掉定时器取整导致的帧节奏上限/抖动 | 低 | `--metrics-file` FPS/`wait_ms_total` 前后；帧间隔直方图 |
| A16 | `main.cpp:15661-15665`；`entity_interp_view.cpp:371` | `--entity-interp` 下遍历 2048 槽逐个 `byEntity` 查找 | 遍历索引中的活跃实体 | 低 | 插值开启时 QPC |

## 2. 结构性改造（需设计/线程/流式/缓存）

| # | 证据 | 机制 | 预期 | 风险 |
|---|---|---|---|---|
| B1 | `demo_header_entity.cpp:658/663-708` | 每 scene tick 深拷贝整个 checkpoint（≤2048 EntityState，各含属性 map），再回放 ≤128 包并逐属性拼 key | 最大的每 tick CPU/分配开销，可数量级下降 | 高：快照/seek/CA-02c 写回语义 |
| B2 | `demo_header.h:345-369`；`demo_header_entity.cpp:239-244` | 8 live + 96 archived **完整** 2048 状态快照 | 数百 MB 保留与扫描拷贝 | 高 |
| B3 | `main.cpp:9349-9525`；`native_renderer_world.cpp:483-500`；`bsp_map.cpp:1085-1127/1440-1530` | 启动串行：VMT/VTF 读→解码→缩放→图集→光照图，全在首帧前；默认分析扫描再全解码一遍 | 启动最大收益（注释自述 17-20 s） | 高：D3D11 单线程上下文/确定性 |
| B4 | `vpk_archive.cpp:61-205`；`asset_root.cpp:143-147`；`item_schema.cpp:138-146` | VPK 目录树/demo 索引/解码 VTF/item schema 每次进程重建，无磁盘缓存 | 跨启动复用 | 中：失效与安装更新 |
| B5 | `native_renderer.cpp:27-35/291-422` | 14+ shader 每次启动 `D3DCompile` | 预编译 DXBC/cso 或按源哈希缓存 | 中：构建管线/编译器耦合 |
| B6 | `main.cpp:16230-16363`；全仓无 frustum 裁剪 | 实体/静态道具无条件提交（≤96+4096）；世界无排序 | 视锥裁剪 + 不透明前到后排序，降 VS/overdraw | 中：裁剪与采集不变量 |
| B7 | `main_hud.cpp:1571-1599`；`native_renderer_frame.cpp:2819-3063` | 静态小地图 ~1230 rect 每帧重推、重扩、重上传 | 静态几何常驻 GPU，仅上传动态标记/文本 | 中：pass 顺序/裁剪不变量 |
| B8 | `bsp_map.cpp:1327/1374/1803`；`native_renderer.h:253-291`；`main.cpp:8203/9060-9065/9922` | 每三角形复制材质名；世界纹理 CPU 层常驻（代码注：256×512² 图集约 270 MiB） | 材质 intern + 上传后释放 CPU 层 | 中：公共结构与 face trace |
| B9 | `vpk_archive.cpp:254-283`；`asset_lookup.cpp:85-111` | 每次 VPK 读开/seek/读/关；每次查找重复规范化路径 | 持久句柄/memory-map；查找只规范化一次 | 低-中 |
| B10 | `main.cpp:16900-18980`；`animation_binding.cpp:977-1413` | 每玩家姿态串行采样，每次分配新 pose/weight/mask/bone 向量 | 按玩家并行 + 复用 scratch | 高：确定性/线程安全 |

## 3. 先做的三个测量（改代码前）

1. **启动 ETW/WPR**（CPU + File I/O + Heap）：归因到 `VpkArchive::open`、`VtfTexture::decodeRgba/boxDownsample`、`D3DCompile`、`BspParser::parse`、`scanKnownDemoMessages`、`queryEntitySnapshotAtOrBeforeTick`。
2. **PIX GPU 捕获** 5 秒播放（HUD/小地图开与关）：draw call、冗余状态、vertex shaded/overdraw、上传字节、每 tick `CreateBuffer`。
3. **现有 QPC + `--metrics-file` 稀疏 checkpoint**：包住 `queryEntitySnapshotAtOrBeforeTick`、`buildInstances`、`setEntityModelInstances`、`setEntityBoneMatrices`、`pushFramePanels`、`draw`；暂停 vs 播放、HUD 开关对比。trace 只开 checkpoint 段。

## 4. 明确不优化（审计确认非每帧）

- 静态世界 VB/IB 只上传一次（`native_renderer_world.cpp:241`）。
- 光照图图集只上传一次（`main.cpp:11370`）。
- Shader 是固定集启动编译，不是每帧 PL 变体。
- 正常路径无每帧 render-target resolve/copy（只在采集路径）。
- 无 `SetTimer`；`InvalidateRect` 不是每帧。
- 但：最小化窗口仍按 120Hz 渲染（A15 的 timer 侧之外，可加 `IsIconic` 节流）。

## 5. 建议执行顺序（待你审）

1. **A15/A1/A9/A10/A11**（计时与 HUD/UI 每帧浪费，风险低）→ 先测后改，收益直接可感。
2. **A3/A12/A2**（动态 brush/VIS 裁剪/实体 bundle 的每 tick 拷贝）。
3. **B3/B4/B5**（启动：并行/缓存/预编译 shader）——最大启动收益。
4. **B1/B2**（快照与 checkpoint 内存模型）——最大每 tick 收益，但风险最高，需要单独设计。
5. B6/B7/B8/B9/B10 按 PIX/ETW 数据排期。

## 6. 待你拍板

- 优先级：先做「启动快」还是「每 tick 稳/省内存」？
- 是否接受引入**磁盘缓存**（VPK 索引/解码 VTF/demo 索引）？会新增一个缓存目录与失效规则。
- 是否接受**后台线程**做扫描/解码（首帧先出画面）？涉及确定性门禁与线程安全。
- 是否接受 **shader 预编译**进构建产物（`.cso`）？
