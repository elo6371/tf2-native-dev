# demo 解码器优化方案（2026-12-09，只读审查，未改任何代码）

> 依据：四路只读代码审查（实体历史 / 位流与字符串表 / 扫描主循环与事件 / 公共接口与验证手段）。文中行号都是 `t117-merge` 当前代码的行号；没有实测支撑的判断标 **UNVERIFIED**。本文是方案，不是任务单，哪一项立项由所有者决定。

## 0. 一句话结论

位读取器本身不慢（已按 64 位字批量读）。真正的开销在三处：**每 128 个包把 2048 个实体槽整表深拷贝一次做 checkpoint**、**属性存在 `unordered_map<string,…>` 里、到处用线性后缀匹配查属性**、**每个包有四个子模块各自把整张实体表再遍历一遍**。这三处都能在"解码输出逐字节不变"的前提下优化。

但仓库里**没有任何一次 `TF2_SCAN_PROFILE` 分段实测数字**，"启动 22 秒里一半在 ckptCopy"这个说法查不到出处。所以第一步必须是测量，不是动手。

## 1. 现状

| 项 | 事实 | 出处 |
|---|---|---|
| 规模 | 11 个文件约 7,900 行；`demo_header.h` 1,812 行，被 66 个文件 include | — |
| 读文件 | 流式读，`ifstream` + 512KB 缓冲，payload 缓冲复用 | `demo_header.cpp:385-420` |
| 线程 | 单线程同步扫描，打开录像时一次跑完全文件 | `demo_session.cpp:123,159` |
| 消息分派 | 按 6 位 type 的 if-else；每条消息只解一次，没有重复解析 | `demo_header.cpp:212-240` |
| 位读取 | `MessageBits::read` 一次读 8 字节再移位，每次调用做边界检查 | `demo_header_internal.h:39-58` |
| sendprop | `switch(prop.type)` 分派；flatten 表只在 DataTable 包时建一次 | `demo_header_net.cpp:172-283,576` |
| 实体属性存储 | 每个实体一个 `unordered_map<string, EntityPropertyValue>`，每个属性写入都要哈希整串键 | `demo_header_entity.cpp:91-160` |
| checkpoint | 每 128 包一次，`push_back` 时按值拷贝 2048 个 EntityState | `demo_header_entity.cpp:568-573` |
| 历史保留 | 8192 事件或 8 个 checkpoint 就 flush 清表，归档 thin 到 96 个快照（硬编码，无推导依据） | `demo_header.h` 约 396-403、`entity.cpp:371,533-577` |
| 汇总结构 | `DemoNetworkSummary` 占头文件 37%（约 675 行），约 400 个字段、57 个 vector | `demo_header.h:900-1574` |

## 2. 瓶颈排序（从代码推断，全部 UNVERIFIED，待第 3 节阶段 0 实测确认）

1. **checkpoint 整表深拷贝**（`entity.cpp:569`）。按 500 个活跃实体×80 个属性估算，一次约 8MB、约 8 万次堆分配，整份录像要做几百次。之后写临时盘时还要再序列化一遍。
2. **播放时的快照查询也整表深拷贝**（`entity.cpp:1587,1610-1612`），然后线性扫窗口内最多约 1024 个包。这是每帧都会走的路径，跟帧率有关，不只是启动时间。
3. **属性查找**：投射物每个实体最多 6 次全属性线性扫描（`track.cpp:179,293,300-310`）；`findPropertySuffix` 在 events 里被调用 7 处，每次都重扫整表并重复 `strlen`。
4. **每包四次全表遍历**：投射物、相机、transform、travelled 各遍历 2048 槽（`entity.cpp:1307-1335`）。
5. **Enter 更新最多 3 次整表拷贝**（`entity.cpp:1133,1231,1234-1236`）；temp entity 每个都深拷贝一次属性表（`events.cpp:388`）。
6. 小项：Vector/VectorXY/Array 每次解码都临时构造带 `std::string` 的 `SendPropSchema`（`net.cpp:660,677,709`）；字符串表历史用 `vector::erase(begin())`、复制而非移动、create 时不 reserve；baseline 字节数每条都全量重算（`strtab.cpp:508`，O(n²)，n≤1024）。

## 3. 分阶段方案

每个阶段完成后单独提交（§23 规则），每一项都必须过第 5 节的验收清单。

### 阶段 0：先测量、先锁基线（必须先做，半天量级）

- 补上 `postMs` 计时：`ScanBreakdown::postMs` 定义了但从没赋值（`demo_header.cpp:55`），扫描后处理（`:556-615`）是测量盲区。
- 用 `TF2_SCAN_PROFILE=1` 跑 snakewater、bagel、pl_upward 三份录像，记下 `scan-profile:` 和 `entity-scan-profile:` 两行的分段数字（含 `ckptCopy`、`archiveDisk`、`tail`），写进本文。
- 用当前 exe 对第 5 节列出的录像生成全部 probe 输出，存为基线；**同一 exe 先跑两遍**，确认哪些输出本来就是确定性的。
- 根据实测结果决定阶段 2 和阶段 3 谁先做。

### 阶段 1：低风险小改（位流和输出都不变）

| 改动 | 位置 | 收益 | 风险 |
|---|---|---|---|
| Vector/VectorXY 直接按 (bits, flags, low, high) 解 Float，不再临时构造 schema；Array 的元素 schema 和 countBits 在 flatten 时预算 | `net.cpp:576-735` | 中高（每个属性都走） | 低。参数完全相同，读位数和浮点算式不变；DB-1 门禁兜底 |
| Clip-1 判断改成 flatten 时预算的标志位，去掉热路径字符串比较 | `net.cpp:596-597` | 低 | 低 |
| 字符串表：历史改环形缓冲、拼接 reserve+append、PrecacheSink 改移动、create 时 reserve、baseline 字节数维护累计值 | `strtab.cpp:56-125,141,508,604+` | 中（signon 阶段） | 低。累计值必须与"先减旧值再加新值"等价 |
| Preserve 更新的 `changes` 先 reserve 或复用缓冲；Enter 的历史事件改为共享 `shared_ptr<const EntityState>` | `entity.cpp:1030,1234` | 中 | 无 |
| `readDataTablePacket` 的逐位循环换成现成的 `readBitsToBytes` | `net.cpp:61-71` | 如果真被调用则大，否则为 0（是否调用 UNVERIFIED） | 极低，仍需逐字节比对 |

### 阶段 2：checkpoint 与快照查询（预计启动收益最大）

- checkpoint 改为**写时复制**：`vector<shared_ptr<const EntityState>>`，只为上次 checkpoint 之后被改过的槽生成新对象，其余共享。
- 播放时的 live 快照查询不再整表复制，改成在共享快照上叠加窗口内的改动；窗口内的包用二分或游标定位，不再线性扫。
- 收益：启动的 `ckptCopy` 和序列化分配预计降一个数量级（UNVERIFIED，以阶段 0 数字为准）；播放时每帧少一次 2048 槽深拷贝。
- 风险：解码输出不变，但所有读 `states` 的地方都要改为通过共享指针读，改动中等。

### 阶段 3：属性查找（收益面最广）

- 在 schema 解码时，按 classId 预先算出常用属性（origin、team、owner、health、duck 等）的属性下标，查找从"扫整表做后缀匹配"变成 O(1)。
- 投射物的 6 次扫描合并成 1 次；相机已经用 `switch(name.back())` 单次扫描（`camera.cpp:51-111`），可以照这个写法。
- 四个子模块的 2048 槽遍历合并为一次，或者维护活跃实体列表，只遍历有 classId 的槽。
- **硬约束**：仓库里有至少 4 份后缀匹配实现，语义不一致——`findPropertySuffix`（`track.cpp:23`）和 strtab 里的 findInt/findString 不检查 `.` 边界，`trackSuffixMatch`（`track.cpp:156`）和 `suffixEndsWith`（`entity_model.cpp:35`）检查。**不能直接合并**，否则匹配结果会变。

### 阶段 4：大改（建议放到 v0.1 之后）

- `EntityState` 属性从字符串键 map 改成按属性下标的扁平数组。全局收益最大，但所有按名字查属性的代码都要改，且遍历顺序会变，依赖"首个匹配"的地方（如 `track.cpp:293,300` 的 `break`）可能改变输出。
- `demo_header.h` 拆成 6 个窄头（core / entity_types / events / tracks / view / summary），原文件保留为聚合头，现有 include 一个都不用改；先把 8 个只用一小部分的文件（如 `native_ui.h`、`bullet_tracer.h`、`playback_hud.h`、`model_loader.cpp`）改成窄 include。这一项只影响编译，不影响解码输出，风险最低，可以随时单独做。

### 单独决策项：实体历史精确窗口（会改变播放读数）

- 打开已有的 `retainArchivedDeltas` 精确窗口，配合 `EntitySnapshotReplay` 的增量游标（目前每次查询都新建 Replay，`entity.cpp:1527`），可以消除 1000+ tick 的旧快照问题，**直接修 §19.8 的蹲姿卡住**。
- 这和"保留量 96 还是 512"是同一个决定，建议合并裁决。512 个快照的临时盘代价估算约 1.2–1.5GB，内存基本不涨（UNVERIFIED）。
- 风险：快照结果会从 `Checkpoint` 变成 `Available`，播放读数会变，相关门禁要按新语义复核重钉。它不属于"输出不变"的优化，必须单独立项、单独走三件套。

### 可选：后台化与按需

- 扫描后的统计、motion/audit 分析（`demo_session.cpp:183-200`）放后台线程，先让工作区出来。
- 扫描后的属性 substring 统计（`demo_header.cpp:595-605`）是纯诊断，可以去掉或改成按需。
- 投射物轨迹一开就预留 200 万条样本；相机采集对每次扫描都无条件开启（`demo_session.cpp:124,140-144`）。这两处可以改成只在需要时采集。
- 注意：任何并行都要先把 entityStates 做快照，否则多个模块同时读写一份状态会冲突。

## 4. 不建议改的

- **`MessageBits::read` 的边界检查语义**：它和 `limited()`、`minimumRemaining_` 一起决定坏数据在哪里被拒绝，改了可能让拒绝位置偏移。
- **流式读改成整文件读入**：收益不明显，还会增加大录像的内存峰值。

## 5. 验收清单（每一项改动都必须过）

1. 改前改后两个 exe，对每份录像分别跑 `entity_protocol_probe <dem>` 和 `demo_open_probe <dem> --scan`，再分别加 `--events`、`--temps`、`--fx-census`、`--hud-census`、`--userinfo-dump`，全部 `cmp`。**任何一个字节不同都要逐条解释**；解释不了就不合。
2. 每个 exe 先自己跑两遍，排除本来就不确定的输出（见第 6 节第 2 条）。
3. 门禁：`check-probe-output-additive.sh`、`verify-entity.sh --mutation`、`check-oracle.sh`（9 份录像对 demostf oracle）、`source-tv-coverage-check.sh`、`db1-parent-parity-check.sh`、`census-negative-test.sh`、`oracle-recording-types.sh`。
4. 性能：同一份录像改前改后各跑三次 `TF2_SCAN_PROFILE=1`，报告各分段的中位数。
5. 录像：`D:/TF2_Demo_Player/testdata/demos/` 下的 bagel_rc13、snakewater_final1、pl_upward_f12、bagel_rc11；`work/protocol-rescue-20261005/73.dem`；cp_sultry POV `autorecord_2026-06-16_21-42-44.dem`；完整清单见 `evidence/corpus-calib/demos.txt`。

## 6. 待证项与顺带发现

1. **没有实测分段数字**。仓库里唯一的数字是启动器分析扫描总计 10.6–11.3 秒（`PERF-OPTIMIZATION-EXECUTION-CHECKLIST-2026-12-07.md:52`），没有分段。
2. **可能存在的既有不确定性**：两份不检查 `.` 边界的后缀匹配，在多个属性都能匹配时，返回哪个取决于 `unordered_map` 的遍历顺序。理论上同一份录像不同次运行可能读到不同属性。这可能本身就是一个 bug，阶段 0 的"同一 exe 跑两遍"可以验证。
3. `readDataTablePacket` 是否在主流程里被调用：UNVERIFIED。
4. `animation_phase_tick_pure.h` 疑似多余 include `demo_header.h`：UNVERIFIED。
5. D-29 记录里"解码报告字节一致"用的是哪个脚本：没找到。

## 7. 建议的执行方式

- 阶段 0 和阶段 1 可以交给 lead 或 Codex 在独立工作树里做，每项单独提交。
- 阶段 2、3 先看阶段 0 的数字再定优先级。
- 阶段 4 和"实体历史精确窗口"需要所有者单独拍板。
