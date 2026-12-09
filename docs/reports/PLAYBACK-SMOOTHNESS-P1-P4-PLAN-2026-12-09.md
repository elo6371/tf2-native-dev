# 播放流畅度 P-1~P-4 计划（2026-12-09 18:26 所有者裁决：登记 P-1~P-4，先做 P-1、P-2）

> 起因：所有者观察到 Demo Analyser（DA）播放明显更流畅。对比结论：差别不在解析器（DA 只在加载时解析一次，`[DA] view.rs:1177`、`recording.rs:1616-1676`），在于**每帧按小数 tick 插值（含相机）**、**播放数据常驻内存**、**帧节奏**。本文件只写计划，未改代码。所有出处为 12-09 当天读 t117-merge 工作树所得。

## 0. 现状对照（出处）

| 项 | DA / Source | 我们 |
|---|---|---|
| 相机插值 | DA：两帧间 lerp 眼位、lerp_angle 角度 `[DA] view.rs:1676-1697`；Source：每帧 `InterpolateViewpoint` `[S] engine/cl_demo.cpp:1452-1568`，`demo_interpolateview` 默认 1 `:46`，由 `gl_screen.cpp:252` 每帧调用 | 眼位按整数服务器 tick 查相机行 `main.cpp:862-910`（精确命中或回填≤2 tick `:839`），角度取 `findObserverViewAtOrBeforeTick` 的 at-or-before 样本 `main.cpp:17489-17493`，设相机 `:17678-17679`、`:17871-17872`；**无插值** |
| 实体插值 | DA：玩家/物体/道具都插 `view.rs:1627-1640, 2160-2163, 2750` | 交互默认只开玩家 `main.cpp:8409-8410, 8465`，`demo_session.cpp:210-213`；投射物另有小数路径 `main.cpp:18127-18131` |
| 帧节奏 | Source：`mat_vsync` 默认 0 `[S] materialsystem/cmaterialsystem.cpp:1741`；`fps_max` 限帧 `[S] engine/sys_engine.cpp:72, 257-266`，尾段忙等补睡眠误差 `:344-384` | 默认关 vsync `native_renderer.h:179`、`settings_store.cpp:151`；目标 1/120 s `main.cpp:2663`；等待夹在 1..16 ms 且向上取整到毫秒 `main_frame_wait.cpp:27-28`；`Present(vsync?1:0)` `native_renderer_frame.cpp:3044` |
| 播放取数 | DA：逐帧紧凑数组+二分 `recording.rs:86, 463-494` | 检查点步长 128、保留 8 个、归档 96 `demo_header.h:400-405`；交互播放归档写盘 `main.cpp:8468-8470` |

实测基线（`PROJECT-STATUS-2026-12-09.md` §帧间隔现状）：1× 平均 67.56 FPS，P50 14.40 / P95 17.95 / P99 25.05 / 最长 48.00 ms；CPU 场景中位 12.3–12.7 ms，GPU P95 1.47–1.69 ms。帧率（~68）与 tick 率（~66.7）接近，大多数帧走 1 tick、时而 0 或 2 tick，整 tick 定位的相机因此一顿一顿。

## 1. P-1 相机插值（先做）

**做法（照 `[S] cl_demo.cpp:1497-1568`）**
1. 时刻：用 `g_playbackControl.fractionalTick()`（`playback_control.h:228-230`）经 `mapPlaybackTickToServerTick`（`playback_control.h:293-314`）得小数服务器 tick `T`。不加额外回退延迟：Source 只在 `m_nMaxClients==1` 时回退 `:1469-1479`，TF2 多人录像不适用；与 CA-02 计划一致。
2. 眼位：取 `floor(T)` 与下一条相机行（同一 `queryCameraTickSample`，`main.cpp:876-877` 已报告 `nextTick`），`frac=(T-prev)/(next-prev)` 夹到 [0,1]（`:1499-1501`），线性插值 origin 与 viewOffsetZ（`:1552`）。
3. 角度：前后两个 `DemoViewSample` 做四元数 slerp（`:1554-1561`）；与 12-01 裁决②（CA-02c 统一 slerp）一致，复用 `entity_interp_quat.h:176` `slerpAnglesDeg`。
4. 不插值、停在前一条（`:1537-1549`，"让瞬移自然发生在下一帧"）：位移速度 > 4000 u/s（`demo_interplimit` `:66`）或角速度 > 2000 °/s（`demo_avellimit` `:67`）；seek/跳转后首帧（对应 `m_bResetInterpolation` `:460, 2396`）；前后两行 entityIndex 不同、lifeState/observerMode 变化、任一行缺 origin/offset/angles 标志（沿用 `main.cpp:1192-1214` 的拒绝条件）；下一行不存在。
5. 下游自动受益：第三人称追尾取 `g_scenePovEye.eye`（`main.cpp:17724`），音频听者（`:16984-16988`）同源。
6. 开关：`--camera-interp on|off`。交互播放默认 on，其他（抓帧/门禁）未指定时 off，照 `defaultPlayerInterp` 的写法（`main.cpp:8409-8410`）。抓帧武装时强制 frac=0（D-95 逐 tick 步进 `main.cpp:16874-16883` 保持不变）。
7. trace：每帧一行 `camera: interp T= prev= next= frac= held=<reason>`，并累计 held 各原因计数。

**验收**
- A：两族 pin（alpha 64161 / beta 26866）与默认关逐字节 SAME（off 路径结构性不动）。
- B：同一 POV 录像 1× 播放 20 s，统计"玩家在动但眼位本帧位移为 0"的帧占比和逐帧眼位步长的变异系数；on 相对 off 应显著下降（off 基线先测，数值写进报告）。
- C：变异——把 frac 强制为 0 必须让 B 指标回到 off 水平；把阈值改成 0 必须让 held 计数等于帧数。
- D：所有者 A/B 主观观看（同一段，on/off 各一次），记 CHECKLIST。

## 2. P-2 帧节奏（与 P-1 并行，均不依赖画质待决项）

**做法**
1. 精确限帧，照 `[S] sys_engine.cpp:344-384`：睡眠到剩余约 1–2 ms，剩下忙等到期；替换现在"夹 1..16 ms、毫秒向上取整"的等待（`main_frame_wait.cpp:27-28`）。高精度可等待计时器已有（`:8-12`），保留。
2. 目标帧时长：交互播放取当前显示器刷新率（DXGI 输出刷新率），不再写死 1/120（`main.cpp:2663`）；LowMemory 档原有 60/30 规则（`main.cpp:16796-16797`）不动。
3. vsync：保持 Source 默认关（`cmaterialsystem.cpp:1741`），设置里已有的 `--vsync`（`main.cpp:6510-6511`）照旧可开；验收时 on/off 都测一组，数据出来后再决定是否改默认（改默认需所有者批准）。
4. 抓帧/门禁路径不受影响（它们走 D-95 tick 步进，不靠墙钟）。

**验收**
- 同条件（Process 实录、1280×800、音频关、追踪开）1×/0.5×/0.25× 各取 P50/P95/P99/最长和帧间隔标准差，与上表基线对比；要求 P99 和标准差下降、平均 FPS 不降。
- 两族 pin SAME。

## 3. P-3、P-4（登记，P-1/P-2 完成后再排）

- **P-3 插值扩到非玩家实体**：建筑、动态 brush、掉落物。现交互默认只插玩家（`main.cpp:8465`，`request.entityInterpPlayersOnly` `demo_session.cpp:217`）。前置：P-1 合入。规则沿用 CA-02c（slerp、hold 条件）。
- **P-4 去掉播放时快照尖峰**：给画面需要的字段（origin/angles/model/sequence/cycle/flags）建内存紧凑逐 tick 轨迹，做法同相机轨迹（`demo_header.h:550-575`）、投射物轨迹（`:416-440`），参考 DA 的逐帧数组（`[DA] recording.rs:96-117, 463-471`）。需先出内存预算（`demo_header.h:562-563` 记录过全量逐 tick 2.41 TiB，所以只能收窄字段）。前置：P-2 测量完成，确认尖峰来源。

## 4. 就绪队列与分工

| 项 | 写 | 审 | 落刀 | 前置 | 状态 |
|---|---|---|---|---|---|
| P-1 | B（CA-02 插值线） | C | F（main.cpp） | 无 | 就绪 |
| P-2 | F | C | F | 无 | 就绪 |
| P-3 | B | C | F | P-1 合入 | 排队 |
| P-4 | B 出预算稿 | C | F | P-2 测量 | 排队 |

与 §28 DA 档：互不阻塞；P-2 的帧率测量结果可同时作为 DA-5（4×MSAA）的帧率依据。
