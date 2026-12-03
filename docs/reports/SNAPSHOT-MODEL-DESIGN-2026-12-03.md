# 每 tick 快照/Checkpoint 内存模型设计（B1/B2，2026-12-03 只读设计）

> 目标：在快照内容逐位不变的前提下，消除每 scene tick 的全量深拷贝与重复 key 构造。**先测量、后改**；新模型先以开关启用，旧路径保留一个版本作回退。

## 0. 已确认的成本中心

| 项 | 证据 | 读数 |
|---|---|---|
| 每 tick 基快照深拷贝 | `demo_header_entity.cpp:652-658` | `states = base.states`，≤2048 个 `EntityState`（各含属性 map） |
| 每 tick 回放 | `:663-709` | 重放事件；`fullState` 整 map 替换；Preserve 逐属性拼 key `:706` |
| 每次写入拼 key | `:84/:497/:706` | `ownerTable + "." + name` |
| Checkpoint 捕获 | `:239-245` | 按 stride（128）深拷贝全部状态与 dormant 位图 |
| 归档拷贝 | `:207-210` | 全部 live checkpoint 再拷贝入 archive |
| 保留预算 | `demo_header.h:345-353/:364-369` | 8 live + 96 archived 全量快照 |
| 单个 checkpoint 实测 | `demo_header.h:472-474` | 8,701,402 B；每 tick 全量则 2.41 TiB |

推论：常驻 ~0.9 GB（104×8.7 MB），每 tick 约 4.5 万条 map entry 拷贝（66.7Hz 下 ~3M/s），加回放 key 分配。

## 1. 不可变的不变量（摘要）

I1 查询结果逐位一致（槽 classId、每个属性 key/type/值/arrayElements/lastWriteTick）；I2 状态与 `resolvedTick` 语义不变；I3 live/archive 边界；I4 回放顺序与过滤；I5 absent≠zero；I6 key 组合规则；I7 `lastWriteTick` 与 `preferCandidate` 排序；I8 CA-02c 写回只改调用方，不污染 checkpoint；I9 保留策略（cadence/flush/thinning/去重）；I10 查询是 `(summary,tick,wantDormant)` 的纯函数；I11 dormant 语义；I12 消费者读数不变；I13 `drawn+hidden==input`；I14 不新增对 map 迭代顺序的依赖；I15 探针/fixture 兼容。

## 2. 候选架构

### (a) 不可变 checkpoint 共享 + 可复用 COW 暂存表（推荐）
- `EntityState` 变为句柄：`shared_ptr<const PropertyMap>`；首次非 const 访问时克隆。
- live 解码保持可变表；checkpoint 时只深拷贝**脏槽**，未变槽复用上一 checkpoint 的句柄；所有写入点打脏标记。
- 查询：拷贝基表句柄 + 回放；被触及实体 detach 一次；archive 路径只拷贝句柄。
- 旧 `vector<EntityState>&` 查询保留为 materializer，保证探针逐位一致。
- 内存：典型 checkpoint 8.7 MB → ~40 KB 句柄/索引 + 脏实体状态；最坏（全脏）不变。每 tick CPU：O(2048 句柄) + O(事件+触及实体)，替代 O(4.5 万 entry)+key 构造。
- 风险：中高（类型改到 ~112 个属性访问点；漏打脏标记会静默陈旧）。基线槽已用 `shared_ptr<const EntityState>`（`demo_header.h:1142-1147`），模式有先例。

### (b) 不可变基座 + 增量 overlay（COW 仅改动实体）
- 查询返回 `base* + delta[]`，不复制 2048 槽表；消费者通过合并迭代器读。
- 内存/CPU 理论最优；但 API 面最大（合并 map 语义、迭代顺序、CA-02c overlay、全部 main.cpp 读取点），风险最高。作为 2b 可选。

### (c) 打包/arena 属性存储 + key intern
- 属性 key 预 intern 为 ID，值放连续 arena；快照拷贝变为块引用/rc。
- 内存保证下降（~190B/entry → ~100B 或更低）；每 tick 无字符串 hash/节点分配。
- 表示层重写，风险高；作为 2c 可选。可先做「cheap half」：在 `SendPropSchema` 预计算组合 key，去掉 `:84/:497/:706` 的临时字符串。

## 3. 推荐分阶段

| 阶段 | 工作 | 出口条件 |
|---|---|---|
| 0 测量 | 给查询加 `EntitySnapshotQueryStats`（拷贝状态数、回放事件、fullState 次数、key 构造、状态、基 checkpoint、QPC）；metrics CSV 列；`entity_model_probe --history-stats` 扩展 | 基线 p50/p95/p99、分配计数、checkpoint 字节、脏比例、live/archive 计数；暂停/播放/seek 记录 |
| 1 低风险 | 预计算组合 key；按 `(summary,tick,generation)` 的只读 memo；复用 `currentEntityStates`/dormant 缓冲 | 探针逐字节一致；key 构造与 `snapshot_us` 下降；Phase 1 门禁全过 |
| 2a 主模型 | 实现 (a)，新路径先 `--snapshot-model=shared` 开关启用，旧 materializer 保留 | 采样/全 tick 快照 parity；消费门禁；再翻默认 |
| 2b/2c 可选 | 若仍以 2048 句柄拷贝/回放为主 → (b)；若分配/内存仍为主 → (c) | parity + 全门禁 |

回退：新旧路径并存一个版本，parity 失败按开关回退，不 revert。

## 4. 必须跑的验证

- 每阶段：`entity_model_probe --self-test`、`entity_message_fixture_probe`、`entity_dormant_probe`、`history-coverage-check`（保留 tick 列表/`sampled=512`/`worst<=2*floor`）、DB-1 parity、CA-02b/CA-02c 探针与 `ca02b-entity-interp-check`。
- 2a+：新增 `--snapshot-parity`（旧 materializer vs 新视图，512 采样 tick × 9 份 demo，深比全部字段 + dormant 位）+ 消费端 parity（`readPlaybackHud`、`rankPropertyCandidates` 顺序、`extractTransform`、`sampleOverlayEntities`）；seek 矩阵（前/后/随机/重复同 tick/gap/CA-02c 写回后再查）；变异（改一个属性/丢一个事件/改 resolvedTick，parity 必须红）。
- 贯穿 pin 不变量：alpha `68fc0c59…`、beta `4dc4f051…` SAME；history-coverage、PLAYER-ANIMATION-PIXELS、SPECTATE、ENTITY-MATERIAL、MATERIAL-COVERAGE/face-trace、`drawn+hidden==input` 不变；新增探针时 `exe_count=64→65` 属有意变更。

## 5. 待你拍板（开放问题）

1. 允许改 `EntityState` 表示（共享句柄/COW/interned key），还是 112 处属性访问必须源码兼容？
2. 产品查询可否返回新视图类型，还是 `vector<EntityState>&` 必须保持唯一公共契约？
3. B2 的内存预算，以及 Phase 0 显示脏比例高时是否允许 B2 延后过 v0.1？
4. 保留上限（8 live/96 archive/stride 128）是否冻结？调整会动 history-coverage 与 T44/T45/T46 读数。
5. 漏打脏标记只靠 parity 探针抓，还是 debug 构建加断言/校验和？
6. 有没有人依赖 `unordered_map` 迭代顺序（`playback_hud.cpp:15-28` last-dotted-wins）？可否显式化并确定化？
7. B1 是否允许后台解码/预取线程，还是必须单线程？
8. parity 的 oracle 用旧 materializer（同路径），还是冻结一份改动前快照转储（更强但占存储）？
