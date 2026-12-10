# 解析器排查：实体包 19 个 / tick 基准 / 尾部 4 字节（2026-12-10 11:53 所有者指示）

## 1. 三条"证据"逐条核对

用独立遍历器（`D:/TF2_Native_Delivery/handoff/tools/demo_walk.py`，消息布局照 `[DA] vendor/tf-demo-parser/src/demo/message/*.rs`，只数命令和消息、不解实体属性）读 `E:/demo测试` 下全部 19 份录像：

| 证据 | 核对结果 | 结论 |
|---|---|---|
| 文件末尾 4 字节未被索引 | 19/19 份末尾都是 `07` + 24 位 tick，tick 值等于录像头 ticks | 这是 dem_stop 记录：命令字节 + 3 字节 tick（`[DA] tf-demo-parser/src/demo/packet/stop.rs`：`read_int::<u32>(24)`）。产品索引已按此处理（`demo_header_core.cpp:122, 257`）。**不是截断。** |
| 网络 tick 与录像 tick 不在同一范围 | 19/19 份都如此：STV 首个包之后 网络 tick − 录像 tick 是常数（例：Process STV 48844、Sunshine c645 21441），POV 录像偏移约 0–60000 | 网络 tick 是服务器 tick，录像 tick 从开录算起，本来就差一个偏移；产品已有 `serverToEntryOffset`。**不是异常。** |
| 只解出 19 个实体包 | 19/19 份 svc_PacketEntities 数 = 录像头 frames（±6） | 正常录像几乎每个数据包都带一个实体包。只有 19 个，只能是解析器在读实体包之前或实体包头上失败。**这一条才是真问题。** |

## 2. 产品解析器里会造成"实体包只有 19 个"的位置

`entities=` 计数是 `summary.packetEntitiesCount`，只在 `readPacketEntities` 走到 `demo_header_entity.cpp:1455` 时加一。达不到的路径：
1. 同一包内排在前面的任一消息读失败：`decodeDemoMessageStream` 遇到 `packetValid=false` 直接 `break`（`demo_header.cpp:243`），后面的实体包不读。
2. 实体包头被拒：`demo_header_entity.cpp:1142-1147`（`updatedEntries > maxEntries`、`payloadBits > remaining` 等直接 `return false`）。
3. 未知消息类型：`demo_header.cpp:235` 放弃整包。

19 份本地录像都没有触发 2（`updatedEntries > maxEntries` 计数为 0），说明是那份录像特有的。**需要拿到那份录像**，用遍历器和产品 trace 的 `epfirst/epstage/epname`（`main.cpp:11938-11950`）对照，定位第一个失败的消息。

## 3. 顺带查到的结构性问题（与 19 个无直接关系，但会放大任何一次失败）

一包实体解码不完整后，`entityHistoryHasGap=true` 并清空历史（`demo_header_entity.cpp:1461-1479`）；此后**所有增量包都不进历史**，直到出现非增量的完整更新（`:678-683`）。STV 录像开头之后几乎没有完整更新，所以一次失败 = 后面整场的实体快照停在失败前。实时实体表还在更新（注释 `:1475-1478`），可以拿它在下一个完整解码的包重建检查点。
- Source 遇到坏实体包是报错停播（`[S] engine/cl_ents_parse.cpp:305, 314, 338, 378, 450, 464, 477` 均为 Host_Error），tf-demo-parser 同样整体报错；"跳过坏包继续播"是我们自己的容错设计，所以恢复策略也要我们自己定。

## 4. 工作项

| 项 | 内容 | 写 | 审 | 落刀 | 前置 |
|---|---|---|---|---|---|
| PARSE-0 | 用遍历器 + 产品 trace（`TF2_NATIVE_TRACE`）读出错录像，定位第一个失败的消息类型、tick、字段 | B | C | — | **所有者提供录像路径** |
| PARSE-1 | 按 PARSE-0 结果修对应读取函数（照 `[DA] tf-demo-parser` 同名消息） | B | C | F | PARSE-0 |
| PARSE-2 | 历史断档恢复：断档后第一个完整解码的增量包，用实时表建检查点继续记历史；断档区间标记为不可精确回放 | B | C | F | 无（可并行） |
| PARSE-3 | 加门禁：遍历器数出的实体包数与产品 `entities=` 相差超过 1% 即红；19 份本地录像全跑 | C | C | F | PARSE-1 |

验收：出错录像 `entities=` 与遍历器一致（差 ≤ 6，即开头签入包），`entityfail=0` 或每条失败有具名原因；两族 pin SAME；19 份本地录像读数不变。
