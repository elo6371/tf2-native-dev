# D-29 实现批准：两套baseline机制确认独立，真实缺口已坐实（所有者 2026-12-02 11:47）

## 背景
见 `docs/DEFECT-REGISTER-A1-ANIM-2026-11-25.md:356`（原始登记，要求先确认`svc_PacketEntities`的`updateBaseline`位刷新机制与class-keyed instancebaseline是否无关，再决定是否实现）与`docs/reports/V02-BUFFER-RECLAIM-2026-12-02.md`第4条（此前只批准做确认步骤）。

所有者2026-12-02 11:47裁决：**批准实现**。

## 确认结果（PM助手直接查源码坐实，非转述）

**两套机制确认是独立的：**

1. **class-keyed instancebaseline**（已实现）：`native/src/demo_header_strtab.cpp:460-493` `recordInstanceBaselineEntry`——以**服务器类id**为key（`text`解析成`classId`），存入`summary.instanceBaselines[classId]`，是字符串表`instancebaseline`的create/update路径（`:642-659`），每个class一份静态基线，用于该class的实体第一次被看到时的delta解码参照。

2. **svc_PacketEntities的per-entity双槽翻转位**（**解析了但从未使用**）：`native/src/demo_header_entity.cpp:255,258` 确认`updateBaseline`这一位被`bits.read(1, updateBaseline)`读出，但**全文件搜索确认它只在这两行出现，读取之后再没有任何代码引用这个变量**——也就是说产品读到了这个信号位，却完全没有依据它做任何动作。这正对应`[DA] tf-demo-parser state.rs:44`的`[Baseline; 2]`——每个实体独立维护两个基线槽，服务器通过这个位告诉客户端"把当前这份完整状态存进另一个槽"。

**这不是同一套机制的两个入口，是两件独立的事**：前者是按class的静态基线表，后者是按entity的动态双槽缓存。确认成立，和原登记里怀疑的"是否与那13类差异无关"一致——它们确实无关，是两条平行的机制。

## 真实缺口已坐实（不是假设）

`native/src/demo_header_entity.cpp:264-276`的`deltaBaseUnavailable`判定逻辑显示：产品目前完全依赖自己维护的`entityHistoryPackets`（按tick的完整历史）做delta解码的参照，**完全没有用到协议本身设计的双槽基线机制**。这意味着：
- 当`entityHistoryHasGap`为真（demo历史有缺口，比如实体离开/重新进入PVS、demo本身有传送造成的跳变）时，当前实现直接判定`deltaBaseUnavailable=true`并放弃该次delta解码。
- 如果实现了真实的双槽基线机制，这正是协议设计用来覆盖这类场景的手段——服务器主动触发`updateBaseline`来保证客户端有一份可用的参照，不需要完整连续的tick历史。

**真实影响**：在有PVS进出/demo跳变的场景下，当前实现会比协议本身能做到的更容易判定"该实体这个tick的数据不可用"，造成不必要的解码缺失。具体影响面（多少真实demo语料会触发`entityHistoryHasGap`）需要实现时用现有语料实测。

## 批准范围
- 实现per-entity双槽基线缓存（依`[DA] state.rs:44`和`[S]`协议字段`updateBaseline`位的真实语义）。
- 收到`updateBaseline=1`时把该实体当前完整状态存入另一槽；delta解码优先尝试已有的tick历史参照，历史不可用时回退到双槽基线。
- 验收需要：实测`entityHistoryHasGap`真实触发率（现有语料）、实现前后同一语料对比解码成功率、两族pin SAME、变异测试（故意不处理`updateBaseline`位，必须让新增的覆盖率断言变红）。
- 按硬规则，实现前仍需先查`[S]`协议源码定位`updateBaseline`位触发时机的精确语义（是逐tick检查还是特定事件触发），不得凭上面的初步确认直接写代码。

## 执行方式
不设固定时间点，排入Phase 3就绪队列，前置条件（空闲worktree+锁窗）满足即可开工。

## 局限
本文件由 PM 助手写入，未提交到 git，需 F 在下一个窗口纳入版本控制，并同步更新 `docs/reports/MASTER-TASKLIST.md`（已同步执行，见下）。
