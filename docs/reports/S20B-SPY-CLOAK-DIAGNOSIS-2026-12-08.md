# §20b Spy 隐身 — 只读诊断报告（w14-cloak）

> 诊断对象：`D:/TF2_Native_Worktrees/t117-merge`（head `327427fc`，branch `task/merge-all`）
> 诊断方式：**纯静态只读**（读文件 / grep / 读既有 evidence 日志）。**未修改任何文件，未 git add/commit/checkout/stash，未新建分支，未运行任何 build-target.sh / \*-check.sh / verify-\*.sh / lockrun.sh**（lead 正在该树上跑门禁套件，避免抢 exe 与锁）。
> 所有结论均给 `文件:行号` + 原文片段；拿不到出处的项明确标注 **UNVERIFIED / 未获得**。

---

## 0. 结论摘要

1. **Q1 — demo 网络态里有隐身相关 netvar，但语料里隐身从未发生。** 属性名全集 dump 确实存在，且含 `m_flCloakMeter`、`m_nPlayerCond`、`m_bFeignDeathReady`、`m_flInvisChangeCompleteTime`、`m_flStealthNextChangeTime`；但 `m_flCloakMeter` 在所有证据里**恒为 `100.000000`**、`m_nPlayerCond` **恒为 `0`**，且仓库已有报告实证 `TF_COND_STEALTHED`（word 0 的 `1<<9 = 512`）**在 word-0 条件位词表里零出现**。即：**读得到，但没有可验证的素材**。
2. **Q2 — float 读取零新增成本。** `native/src/entity_model.cpp:219-225` 已有现成 `readFloatSlot`，条件位用 `:211-217` 的 `readIntSlot`。唯一代价是每多一个后缀多一次 `properties` 全表线性扫描（`:81-98`），且会让 `entity-property-lookup-check.sh` 的 pinned `propertyComparisons=19` 变化，需同步重钉。
3. **Q3 — 渲染侧不需要新 blend state、不需要改着色器、不需要改 GPU 实例记录布局。** alpha 通道**已经全程打通**（`EntityModelDrawInstance.color[3]` → `gpu.color[3]` → 像素着色器 `input.colour.a`）；唯一缺口是一行 —— `native_renderer_entity.cpp:1024` 的 `range.translucent` **只由材质 flags 决定，与实例无关**。最小改动 = CPU 侧 `EntityModelDrawRange` 加一个 bool + bucket 分组键纳入 blend 维度 + `frame.cpp` 两处 blend/depth 选择 OR 上它。
4. **Q4 — 未获得可引用公式。** 只取到 TF2 官方 Wiki 的**定性**时间（隐入 ~1s / 隐出 ~2s / Dead Ringer 瞬时），`CalcPlayerCloakAlpha` 源码未取到。按 §0.2 第 3 条必须标 **UNVERIFIED**，**不得发明 alpha 曲线**。
5. **Q5 — 三件套里 OFF 与变异两项可达成，ON 态是硬缺口。** OFF 态天然零污染（默认 `color[3]=1.0`，新分支只在开关打开时进）；但 ON 态要求"真实触发"，而现有语料**触发不了隐身**，退化成人工注入即违反 `MASTER-TASKLIST.md:19` 的"禁止 NOT RUN 蒙混过关"。
6. **建议档位：中。** 渲染侧改动很小（约 4 处、CPU 侧为主），真正的成本在**素材与出处**两件外部前置；拿不到就先不做。

---

## 1. Q1 — demo 网络态里的隐身状态

### 1.1 属性名全集 dump 存在（不是"未找到"）

仓库里有两份**真正的全属性 dump**，来源是同一套探针代码：

- 产出代码：`native/tools/demo_open_probe.cpp:2865` —— `printf("prop\t%s\ttype\t%d\tx\t%.6f\ty\t%.6f\tz\t%.6f\tint\t%lld\tlastWriteTick\t%d", ...)`
- CLI 入口：`native/tools/demo_open_probe.cpp:1017` —— `--scan --props <entityIndex>`
- 类型列映射：`native/include/demo_header.h:67` —— `SendPropType { Int = 0, Float = 1, Vector = 2, VectorXY = 3, String = 4, Array = 5, DataTable = 6 }`，故 dump 里 `type 1` = **Float**。

两份文件：
- `evidence/wear39-wearable-scan/props-entity-2-owner-player.txt`（`:3` 扫描行 `header=1 recording=SourceTV map=cp_process_f12 commands=120924 packets=120920 ticks=120936 datatable_defs=518 datatable_classes=363 entities=2452832`；`:4` `props entity 2 class 247 count 676`）
- `evidence/gate-unblock-2026-11-22/probes/d4-props-e2.txt`（677 行，`at tick=199999 status=checkpoint`，`entity=2 class=247 CTFPlayer`）

> 注：`d2-props-all-200000.txt` **不是**全属性 dump —— 只有 416 行且只含 `m_vecOrigin` 系列（`DT_BaseEntity` / `DT_Beam` / `DT_LightGlow` / `DT_ParticleSystem` / `DT_TFLocalPlayerExclusive` / `DT_TFNonLocalPlayerExclusive`），不含任何 cloak 属性。不要拿它当反证。

### 1.2 dump 里与 cloak 相关的项（逐条带出处）

| 属性 | 出处 | 读数 |
|---|---|---|
| `DT_TFPlayerShared.m_flCloakMeter` | `props-entity-2-owner-player.txt:245` `prop DT_TFPlayerShared.m_flCloakMeter type 1 x 100.000000 y 0.000000 z 0.000000 int 0 lastWriteTick 48845` | **Float，恒 100.0** |
| 同上（第二份） | `d4-props-e2.txt:242` `entity=2 class=247 CTFPlayer DT_TFPlayerShared.m_flCloakMeter type=1 x=100.000000 ... int=0` | **恒 100.0** |
| `DT_TFPlayerShared.m_bFeignDeathReady` | `props-entity-2-owner-player.txt:236` `type 0 int 0 lastWriteTick 48845`；`d4-props-e2.txt:233` `int=0` | Int，恒 0 |
| `DT_TFPlayerShared.m_flInvisChangeCompleteTime` | `:251` `type 1 x 2546.885010`；`d4-props-e2.txt:248` `x=2809.894775` | Float，**有非零值**（但非隐身发生的证据） |
| `DT_TFPlayerShared.m_nPlayerCond` | `:288` `type 0 int 0 lastWriteTick 167144`；`d4-props-e2.txt:285` `int=0` | Int，**恒 0** |
| `m_nPlayerCondEx` / `Ex2` / `Ex3` / `Ex4` | `:289-292` 均 `type 0 int 0`；`d4-props-e2.txt:286-287` `Ex int=0` / `Ex2 int=0` | Int，恒 0 |
| `DT_TFPlayerConditionListExclusive._condition_bits` | `:211` `type 0 int 0`；`d4-props-e2.txt:208` `int=0` | Int，恒 0 |
| `DT_TFPlayerConditionSource.m_pProvider` | `:212` `int 2097151`；`d4-props-e2.txt:209` `int=2097151` | 无效句柄哨兵 |
| `DT_TFPlayerSharedLocal.m_flStealthNextChangeTime` | `:302` `type 1 x 2518.399902` | Float |
| `DT_TFPlayerSharedLocal.m_flStealthNoAttackExpire` | `:303` `type 1 x 2546.885010` | Float |
| `DT_TFPlayerClassShared.m_iClass` | `:206` `type 0 int 3 lastWriteTick 48845` | **classId = 3**（本报告不断言其对应职业） |
| 伪装族（供区分，非隐身） | `:257 m_hDisguiseTarget int 2097151`、`:258 m_hDisguiseWeapon int 2097151`、`:266 m_iDisguiseBody`、`:267 m_iDisguiseHealth`、`:282 m_nDisguiseClass`、`:283 m_nDisguiseSkinOverride`、`:284 m_nDisguiseTeam`、`:298 m_bLastDisguisedAsOwnTeam`、`:304 m_nDesiredDisguiseClass`、`:305 m_nDesiredDisguiseTeam` | 全为 0/哨兵 |

**对用户给的候选名的更正（重要）**：

- 实际存在的是 **`m_flCloakMeter`**，**不是** `m_flMeterCloak`，也**不是** `m_cloakMeter`；
- **没有** `m_flCloakFade`；
- **没有** `m_bFeignDeath`，只有 **`m_bFeignDeathReady`**。

### 1.3 用户背景里那条"零命中"结论的准确表述

背景说"全仓库搜索 `m_bFeignDeath`/`cloakFrac`/`disguiseTeam`/`CTFSpy` 零命中"——这在**源码**层面成立（产品侧确实没实现），但**不等于网络态里没有这些属性**：属性名是从 demo 的 datatable 里读出来的，不需要产品源码出现该字符串。上面 1.2 的表格就是证据。

顺带印证用户背景的第二条：`m_bDisguiseWearable` 确实是饰品分类里的 netvar 名字，与隐身渲染无关 ——
`props-entity-373-wearable.txt:76` / `props-entity-429-wearablevm.txt:76` / `props-entity-431-wearable.txt:76` 三份均为
`prop DT_TFWearable.m_bDisguiseWearable type 0 x 0.000000 ... int 0 lastWriteTick 48845`；
`phaseC-summary.txt:132` 另含 `DT_TFPlayerShared.m_nDisguiseSkinOverride`。

### 1.4 决定性反证：语料里隐身条件位从未置起

仓库里**已经有一份专门查过这件事的报告** —— `docs/reports/SPY-OFFHAND-2026-12-06.md`：

- `:20` 表格行：`| 隐身时主武器显示 | **按穷举关闭** | 两份录像的条件位词表里**没有隐身位**，产品侧也**没有**任何隐身处理 |`
- `:255`：`**这两份录像里没有暴露任何隐身条件位，产品侧也没有任何隐身处理**，因此这一项在现有素材上不可验证，也不应被实现成猜测。`
- `:258` §6.1 标题：`### 6.1 录像的条件位词表（`demo_open_probe --scan --fx-census`）`
- `:262-267` koth_bagel POV（`condEdges=79`）：
  ```
  CTFPlayer.m_nPlayerCond writes=58 changes=57
    values=0:22, 1:1, 3:3, 4:1, 8:8, 12:7, 16:1, 128:7, 2097152:7, 33554432:1
  m_nPlayerCondEx  writes=1  values=0:1
  m_nPlayerCondEx2 writes=1  values=0:1
  m_nPlayerCondEx3 writes=23 values=0:12,262144:11
  m_nPlayerCondEx4 writes=1  values=0:1
  ```
- `:277`（**Q1 的核心答案**）：`**TF_COND_STEALTHED 是 word 0 的 1<<9 = 512，在上面的 word-0 词表里从未出现。** 整个语料里唯一的 512 出现在动作专录的 `Ex` 词里（`0:5,512:1,32768:2`）。`
- `:286-292`：`TF_COND_` 在整个 `native/` 只出现三次 —— `native/src/demo_header_entity.cpp:634 kZoomed = 1 << 1`、`native/tools/demo_open_probe.cpp:2331 kZoomed = 1u << 1`、`native/src/demo_tick_audit.cpp:686 kCondTeleportedBit = 1u << 6`。
- `:294-297`：条件位在产品里只用于开镜 HUD、传送判定，以及 `gameplay_effects.cpp:392-412` 累加 `player.cond[0..3]` 后由 `main.cpp:20892-20912` 用于 `uberBodyTint` / `critWeaponTint`。**视图模型可见性从未读过条件位。**

**结论（Q1）**：
- **"能不能读到隐身状态" = 能。** 属性名与读取机制都在，`m_flCloakMeter` 是 Float（`type 1`），`m_nPlayerCond` 是 Int（`type 0`）。
- **"有没有可验证的隐身素材" = 没有。** `m_flCloakMeter` 恒 100.0、`m_nPlayerCond` 恒 0、`TF_COND_STEALTHED` 零出现。任何"在现有两族录像上验证隐身"的计划都会退化成 NOT RUN。

---

## 2. Q2 — 属性读取路径的成本

### 2.1 现有机制（`native/src/entity_model.cpp`）

- `:35-40` `bool suffixEndsWith(const std::string& name, const char* suffix, std::size_t length)`
  `:37` 注释：`The length is supplied, so this does not re-run strlen per property.`
  末尾：`return name.size() == length || name[name.size() - length - 1] == '.';`
- `:42-52` `int exclusiveRank(const std::string& name)` —— `LocalPlayerExclusive = 0` / 其它 `= 1` / `NonLocalPlayerExclusive = 2`
- `:54-79` `bool preferCandidate(...)` —— 先比 `lastWriteTick`，再比 `exclusiveRank`，最后字典序
- `:81-98` `const EntityPropertyValue* findProperty(const EntityState& state, const char* suffix, std::string* bestNameOut)`
  —— `for (const auto& [name, value] : state.properties)` **全表线性扫描** + `preferCandidate(...)`；
  `:83-86` 注释说明 `properties` 是 `unordered_map`，**first match wins 不是规则**（必须走 preferCandidate）
- `:100-102` 两参重载：`return findProperty(state, suffix, nullptr);`

### 2.2 现成的 float 读取函数（**不需要新增**）

```cpp
// native/src/entity_model.cpp:211-217
std::int64_t readIntSlot(const EntityState& state, const char* suffix, bool& found)

// native/src/entity_model.cpp:219-225
double readFloatSlot(const EntityState& state, const char* suffix, bool& found) {
  const auto* value = findProperty(state, suffix);
  found = value != nullptr;
  if (value == nullptr) return 0.0;
  return value->type == SendPropType::Float ? static_cast<double>(value->x)
                                            : static_cast<double>(value->intValue);
}
```

**`readFloatSlot` 现有调用点只有两处**：`:803` `readFloatSlot(state, "m_flPlaybackRate", hasRate)`、`:810` `readFloatSlot(state, "m_flCycle", hasCycle)`。
`readIntSlot` 调用点：`:709` `m_hActiveWeapon`、`:713`/`:740` `m_hWeapon`、`:731` `m_hOwner`、`:742` `m_nViewModelIndex`、`:744` `m_nModelIndex`、`:785` `m_nSequence`、`:911` `m_hWeapon`、`:958`/`:1100` `m_iWorldModelIndex`、`:1061` `m_hActiveWeapon`、`:1120` `m_fEffects`、`:1124` `m_iState`、`:1392` `moveparent`、`:1393` `m_hMoveParent`、`:1397` `m_iParentAttachment`。

另外 `native/src/gameplay_effects.cpp` 有一套更上层的现成读取：
- `:41` `bool readInt(const EntityState& state, const char* key, std::int64_t& out)`
- `:54` `bool readFloat(const EntityState& state, const char* key, float& out)`
- `:406` `if (readInt(state, "m_nPlayerCond", word)) player.cond[0] |= word & 0xFFFFFFFF;`，`:410` 同法读 `_condition_bits`，再读 `m_nPlayerCondEx/Ex2/Ex3` 进 `cond[1..3]`

### 2.3 成本结论

| 项 | 结论 |
|---|---|
| 新增 float 读取函数 | **不需要**，`readFloatSlot` 已存在（`:219-225`） |
| 新增条件位读取 | **不需要**，`readIntSlot` 已存在（`:211-217`） |
| 新增代码量 | **约 2 行**：`readFloatSlot(state, "m_flCloakMeter", found)` + `readIntSlot(state, "m_nPlayerCond", found)` |
| 运行时成本 | 每多一个后缀 = **一次 `properties` 全表线性扫描**（`:81-98`）。该表 676 项量级（`props-entity-2-owner-player.txt:4 count 676`），每帧每玩家两次扫描，可忽略但**不是零** |
| 隐形副作用（**必须提前报**） | `entity-property-lookup-check.sh` 把 fixture 的 `propertyComparisons` **钉死在 19**（`:188` `assert_eq "fixture propertyComparisons (was 24 before the pre-check)" "$F_CMP" "19"`；`:176` 变异臂钉 24）。**每新增一个 `findProperty` 后缀都可能改变这个读数 → 该门禁需要重钉**。`entity_model.cpp:28-34` 的注释明确说明了这套 pin 的意图："Keeping propertyComparisons in that unit is what lets entity-property-lookup-check.sh's pinned 19 -- and the 24 of its mutation -- remain meaningful readings rather than numbers to re-pin." |

---

## 3. Q3 — 渲染侧缺口与最小改动清单

### 3.1 链路现状：alpha **已经全程打通**（这是本报告最关键的发现）

逐环节核对，五段全部就绪：

1. **CPU 实例记录**：`native/include/native_renderer.h:485` `float color[4] = {0.72f, 0.72f, 0.76f, 1.0f};` —— 第 4 分量即 alpha，默认 1.0。
2. **上传到 GPU**：`native/src/native_renderer_entity.cpp:938-941`
   ```cpp
   gpu.color[0] = instance.color[0];
   gpu.color[1] = instance.color[1];
   gpu.color[2] = instance.color[2];
   gpu.color[3] = instance.color[3];   // ← alpha 原样上传，无需改动
   ```
3. **GPU 记录布局**：`native/src/renderer_internal.h:148-160` `struct EntityModelInstanceGpu { float position[3][4]; float normal[3][4]; float color[4]; std::uint32_t boneOffset; std::uint32_t skinEnabled; std::uint32_t padding[2]; };`，`:166` `static_assert(sizeof(EntityModelInstanceGpu) == 128, "entity instance stride");`、`:167` `static_assert(offsetof(EntityModelInstanceGpu, color) == 96, ...)` —— **128 字节已满，padding 两条都被占用，不能加字段，但也不需要加**。
4. **着色器**：`native/src/native_renderer_shaders.cpp:985` `modelVertexSource`（`:988` `float4 colour : COLOR0;` 输入，`:989` 输出，`:1014` `output.colour = input.colour;`）、`:1020` `modelPixelSource`（`:1064` `float4 main(Input input) : SV_TARGET`），三个 return（`:1076`/`:1086`/`:1088`）**全部以 `input.colour.a` 作 alpha 透传** → **着色器零改动**。
5. **blend / depth state 已存在**：`native/src/native_renderer.cpp:840-851` `worldAlphaBlendDescription`（`SrcBlend = D3D11_BLEND_SRC_ALPHA`、`DestBlend = D3D11_BLEND_INV_SRC_ALPHA`、`BlendOp = ADD`）→ `worldAlphaBlendState_`；`:835-839` `worldBlendedDepthDescription`（`DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO`）→ `worldBlendedDepthStencilState_` → **不需要新增 blend state**。

### 3.2 唯一的缺口（精确到一行）

`native/src/native_renderer_entity.cpp:1024`：

```cpp
range.translucent = (materialFlags & (8u | 64u | 1024u)) != 0u;
```

这是 `range.translucent` 的**唯一赋值点**，**只由材质 flags 决定，与实例无关**。后果：

- 一个 range 覆盖**整个 bucket**（`:1004-1005` `range.instanceStart = packed.size(); range.instanceCount = bucket.items.size();`），而 bucket 的分组键是 `{mesh, skinFamily, body}`（`:655-670` `struct BucketKey`），**不含 alpha / blend 维度**；
- 于是**同一模型里的"隐身玩家"和"未隐身玩家"被塞进同一个 bucket → 同一个 range → 共享同一个 blend 决策**，无法只让其中几个半透明。

`native/src/native_renderer_frame.cpp` 的绘制路径本身**已经支持两趟**，只等 `range.translucent` 说实话：

- `:2220` `for (int blended = 0; blended < 2; ++blended) {` —— 先不透明、后半透明两趟
- `:2222` `if (range.translucent != (blended != 0)) continue;`
- `:2259` `ID3D11BlendState* materialBlend = range.translucent ? worldAlphaBlendState_.Get() : nullptr;`
- `:2264` `OMSetDepthStencilState(range.translucent ? worldBlendedDepthStencilState_.Get() : depthStencilState_.Get(), 0);`
- `:2265` `noteDepthState(range.translucent ? "entity-blended:write-off" : "entity:write-all");`

也就是说：**只要 `range.translucent` 对 cloak range 为真，混合与深度写关闭会自动跟上，无需另写一套状态机。**

### 3.3 最小改动清单

| # | 文件 | 位置 | 改什么 | 必需？ | 影响默认帧？ |
|---|---|---|---|---|---|
| 1 | `native/include/native_renderer.h` | `:3059` `struct EntityModelDrawRange` | 加一个字段，如 `bool instanceAlphaBlend = false;`（纯 CPU 结构体，不涉及 static_assert） | **必需** | 否（默认 false） |
| 2 | `native/src/native_renderer_entity.cpp` | `:655-670` `BucketKey`（含 `operator==` 与 `BucketKeyHash`） | 加一个 `blendMode` 维度，让半透明实例单独成 bucket | **必需**（否则同模型里分不开） | 否（默认值全相同 → 分组结果不变） |
| 3 | `native/src/native_renderer_entity.cpp` | `:645-653` `struct Bucket` + 入桶处（`:975-978` `buckets[inserted.first->second].items.push_back(gpu);`） | bucket 记下 blendMode | 必需（配合 #2） | 否 |
| 4 | `native/src/native_renderer_entity.cpp` | `:1024` | `range.translucent = (materialFlags & (8u\|64u\|1024u)) != 0u \|\| bucket.blendMode == kAlpha;`（或新增 `range.instanceAlphaBlend`） | **必需（核心一行）** | 否（`bucket.blendMode` 默认 0） |
| 5 | `native/src/native_renderer_frame.cpp` | `:2222` / `:2259` / `:2264` / `:2265` | 若走"新增字段"路线，把判断从 `range.translucent` 扩成 `range.translucent \|\| range.instanceAlphaBlend`；若走"复用 translucent"路线则**这 4 处不用改** | 取决于 #4 的路线 | 否 |
| 6 | `native/src/main.cpp` | `:19080-19130`（玩家/道具颜色块，尤其 `else` 分支的 `draw.color[3] = 1.0f;`） | 按读到的 cloak 状态写 `draw.color[3]` | **必需（alpha 来源）** | 否（未隐身时仍写 1.0） |
| 7 | `native/src/main.cpp` | `:20998-21003` `cosmeticDraw.color[0..3] = draw.color[0..3];` / `:21107` `attachDraw.color[3] = draw.color[3];` | **不用改** —— 饰品/挂件已天然继承 body 的 `color[3]` | 否 | 否 |
| 8 | `native/src/native_renderer_entity.cpp` | `:945-962` propIdPass 分支 | **不用改，但要验证** —— id pass 用 `float idColour[4] = {0.0f, 0.0f, 0.0f, 1.0f};` 并强制 `gpu.color[3] = 1.0f;`，正好保证 id 帧不被半透明污染 | 否（现有行为正确） | 否 |

**不需要动的**：着色器（`native_renderer_shaders.cpp`）、blend state 创建（`native_renderer.cpp:835-865`）、GPU 实例记录布局（`renderer_internal.h:148-168`）、`drawModelRange`。

### 3.4 为什么默认帧不会被污染

1. `EntityModelDrawInstance.color[3]` 的默认值是 `1.0f`（`native_renderer.h:485`）；
2. `main.cpp` 里**所有 6 处** instance 构造点当前都把它写死成 `1.0f`（`:17853`、`:17924`、`:19102`、`:19105`、`:19115`、`:21353`，以及 `:19080-19130` 三个分支的 `draw.color[3] = 1.0f;`）；
3. 新增的 blendMode 维度默认值使 `BucketKey` 的分组结果**与今天逐位相同**，range 数量与顺序不变（可用现成的 `TF2_NATIVE_RANGE_LIST` 输出核对，见 `:2238-2244`：`range: ordinal=%d blended=%d slot=%u body=%u key=%s vertexStart=%u vertexCount=%u instanceStart=%u instanceCount=%u translucent=%d textured=%d dbg=%d`）；
4. 开关关闭时第 #4 条那行 `||` 右侧恒 false，与现状等价。

### 3.5 已知视觉风险（要写进门禁/文档，别当 bug）

- **深度写关闭会暴露自身内部几何**：`frame.cpp:2264` 对 translucent range 用 `worldBlendedDepthStencilState_`（`DepthWriteMask = ZERO`），同一个模型的前后表面都会画出来。半透明玩家看起来会有"双层"感。TF2 原版也是这么做的，但要作为**已知观感**记录。
- **半透明趟内不排序**：`:2220` 两趟只区分 opaque/blended，blended 趟内按 bucket/instance 顺序画。多个隐身玩家互相重叠时合成顺序不确定。单人隐身无影响。
- **outline/overlay 仍会画**：`native/src/native_renderer_frame.cpp:2315` 注释 `Contract ordinal 6: after the entity meshes it outlines and after the` —— entity pass 之后还有 outline pass。隐身玩家**仍会带一圈 x-ray 描边**（`native/include/entity_overlay.h:4` `THE OVERLAY CONTRACT -- shared by T52 (team-colored x-ray player outlines)`）。这是设计选择，不是缺陷，但必须显式决定（敌人视角下"隐身但带描边"会很怪）。
- **overlay 复用同一 GPU 结构**：`native/src/native_renderer_overlay.cpp:410-413` `gpu.color[0..3] = item.color.rgba[0..3];`、`:421` `gpu.padding[0] = item.boneCount;`、`:429` `gpu.padding[1] = item.entityIndex;`、`:580` 比较 `padding[1]`。**本方案不动 GPU 布局，所以 overlay 零波及**（这是"复用 color[3] 而不是加字段"的额外收益）。

---

## 4. Q4 — TF2 隐身透明度公式

### 4.1 结论：**未获得可引用公式**

尝试过的路径与结果：
- `grep.app` 搜索 `CalcPlayerCloakAlpha` —— 被 Vercel checkpoint 拦截，未取得源码；
- TF2 Wiki `action=raw` —— 被 Anubis 反爬拦截；
- Bing 检索 —— 无相关源码结果。

### 4.2 唯一取到的可引用材料：TF2 官方 Wiki（**外部参考，未在本仓库验证**）

来源：`https://wiki.teamfortress.com/w/api.php?action=parse&page=Cloak&prop=wikitext&format=json`（HTTP 200，18031 字符）。原句：

> During the process of cloaking or uncloaking, the Spy transitions to or from transparency, creating a whooshing noise in the process.

> While cloaked, the Spy is completely invisible to all enemies.

> The Spy's teammates are able to see him as a semi-transparent silhouette tinted in their team color.

> Cloaking using the Dead Ringer is instantaneous; the other watches require approximately one second to turn the Spy fully invisible.

> Decloaking requires approximately two seconds for all watches.

> Once the Cloak meter is drained, the Spy does not put the watch away and decloak; instead the Spy remains cloaked with a clear visible outline, similar to being bumped into by an enemy.

> After swinging a melee weapon, there is a ~0.8 second delay to being able to start cloaking.

### 4.3 能推出什么 / 不能推出什么

- **能**（定性）：隐身是**随时间线性或近线性的透明度过渡**（"transitions to or from transparency"），隐入 ~1s、隐出 ~2s、Dead Ringer 瞬时；队友视角是"半透明轮廓 + 队伍色 tint"；能量耗尽时保留"可见轮廓"。
- **不能**：alpha 的具体取值曲线、起始 alpha、终值 alpha、是否用 ease、队友/敌人两套 alpha 是否不同 —— **全部无出处**。
- 因此本报告**不给出任何公式**，也不建议在代码里出现 `0.35` / `0.15` 这类无出处常数（`docs/reports/MASTER-TASKLIST.md:22` 明确把 LT-4 的 `0.25 / 0.08 / 1.35` 列为反例）。

**状态标记：`CalcPlayerCloakAlpha` = UNVERIFIED（未获得源码）。**

---

## 5. Q5 — 三件套与新门禁断言草案

### 5.1 三件套逐项评估（依据 `docs/reports/MASTER-TASKLIST.md:18-22`）

| 项 | 要求原文（`:19`） | 本项目评估 |
|---|---|---|
| ① OFF 态两族 pin `SAME` | 两族默认关 pin `alpha: 68fc0c59…（colors=29295）`；`beta: b4da48ee…（colors=26944）`（`:40`） | **可达成**。理由见 3.4：默认 alpha=1.0、bucket 分组不变、开关关闭时 `\|\|` 右侧恒 false。**但必须实测**，不能只靠推理 —— 一旦 `BucketKey` 加了维度而默认值构造不统一，range 数量就会漂。 |
| ② ON 态真实触发且像素/断言 `PASS` | "禁止 `darkened=0` 或 `NOT RUN` 蒙混过关"（`:19`） | **硬缺口**。现有语料**触发不了隐身**（1.4 节：`TF_COND_STEALTHED` 零出现、`m_flCloakMeter` 恒 100）。若靠命令行强制注入 alpha，就不是"真实触发"，按 `:19` 属于蒙混过关。**必须先补一份确证带 stealth 的 POV**，否则这一项无法合规达成。 |
| ③ 变异测试必红 | `:19` ③；写法参照 `entity-material-check.sh:405` `MUTATION-CAUGHT=PASS (...)` / `:408` `MUTATION-CAUGHT=FAIL (...)` | **可达成**，且有现成的负控先例：`native/src/main.cpp:392` 注释 `--entity-tint-mutation` is the negative control for the team-tint fix、`:6076-6081` `bool entityTintMutation = false;`。同一套"负控开关"模式可直接搬给 cloak。 |

**综合：①③ 可做，② 缺素材。** 按 `:20` "缺任意一项一律留在 `wip/*` 分支"，本功能**现在不能进 `task/merge-all`**。

### 5.2 新门禁 `cloak-check.sh` 断言草案（6 条）

前置：必须按 `gate-registry-check.sh` 的规则登记（"每个 `*-check.sh` 必须出现在 `verify-fast.sh`/`verify-all.sh`/`verify-release.sh` 的非注释行，或在 `docs/GATES-UNREGISTERED.md` 有带非空理由的行；两者不可兼得"，`:13-14` `A check that no chain calls is not a gate; it is a file.`）。建议挂 `verify-render.sh`（与 `outline-check.sh` 同族）。

```bash
#!/usr/bin/env bash
# cloak-check.sh -- §20b Spy cloak: per-entity alpha.
# Usage: bash cloak-check.sh [--mutation]
```

1. **`cloak-off-pin-same`**（OFF 态零污染，最高优先级）
   ```
   assert_eq "alpha family frame sha (cloak off)" "$ALPHA_SHA" "68fc0c59…"
   assert_eq "alpha family colors (cloak off)"    "$ALPHA_COLORS" "29295"
   assert_eq "beta  family frame sha (cloak off)" "$BETA_SHA"  "b4da48ee…"
   assert_eq "beta  family colors (cloak off)"    "$BETA_COLORS" "26944"
   ```
   依据：`MASTER-TASKLIST.md:40` 的既有两族 pin。**这是唯一能证明"新通道没污染默认帧"的机器可核对证据。**

2. **`cloak-off-alpha-identity`**（OFF 态每个实例的 alpha 恒 1.0，且 range 分组与基线逐位相同）
   ```
   assert_eq "instances carrying alpha<1 with cloak off" "$CLOAK_INSTANCES" "0"
   assert_eq "entity model range count (cloak off vs baseline)" "$RANGES" "$RANGES_BASE"
   assert_eq "entityTint white/fallback/deferred" "$W / $F / $D" "$W_BASE / $F_BASE / $D_BASE"
   ```
   依据：`native/src/main.cpp:19080-19130` 的三个计数器 `entityTintWhiteInstances` / `entityTintFallbackInstances` / `entityTintDeferredInstances` 已经是可打印读数；`TF2_NATIVE_RANGE_LIST`（`native_renderer_frame.cpp:2238-2244`）已能 dump 每个 range。

3. **`cloak-on-trigger-identity`**（ON 态真实触发 + IDENTITY：draw 行能回连到网络态来源）
   ```
   assert_ge "entities rendered with alpha<1 (cloak on)" "$CLOAK_INSTANCES" "1"
   # 每个隐身实例必须能对上三样东西：entityIndex、cond word、alpha
   #   行格式示例：cloak: entity=7 condWord=0 condBits=0x00000200 alpha=0.000
   assert_eq "every cloak row carries an entity index and a cond word" "$ROWS_WITH_INDEX_AND_COND" "$ROWS"
   assert_eq "every cloak row's cond word actually has the stealth bit" "$ROWS_WITH_STEALTH_BIT" "$ROWS"
   ```
   依据：`outline-check.sh` 的 IDENTITY 写法（`:11` `the gate asserts the PRODUCT's own sample: at every sampled tick, each row carries an entity index, a class name, a team value and a pose, and the draw list it built joins back to those rows by entity index`）。**这条是防"alpha 出来了但不知道是谁"的核心断言。**

4. **`cloak-on-pixels`**（ON 态像素真的变了，且不外溢）
   ```
   assert_ge "changed pixels inside the cloaked player's bbox" "$BBOX_DIFF" "1"
   assert_eq "changed pixels outside the cloaked player's bbox" "$OUTSIDE_DIFF" "0"
   ```
   依据：`outline-check.sh:41` `live frames visible and occluded are asserted as pictures`；`entity-material-check.sh:389` 已有"块内差异"断言写法（`FAIL the model block still holds the atlas-painted pixels ($BLOCK_DIFF:-? changed)`）。`OUTSIDE_DIFF==0` 这条专治"alpha 漏到别的实体上"。

5. **`cloak-idpass-purity`**（id pass 不被半透明污染）
   ```
   assert_eq "propId pass forced alpha for cloaked instances" "$IDPASS_FORCED" "$CLOAK_INSTANCES"
   assert_eq "entity id readback unchanged (cloak on vs off)" "$ID_HASH_ON" "$ID_HASH_OFF"
   ```
   依据：`native_renderer_entity.cpp:945-962` 的 `float idColour[4] = {0.0f, 0.0f, 0.0f, 1.0f};` + 溢出分支 `gpu.color[3] = 1.0f;`。这条断言存在的意义：**一旦有人图省事把 alpha 写进 id pass，所有基于 id 缓冲的门禁（outline / material）会静默退化**。

6. **`cloak-mutation`**（变异必红，配合 `--mutation` 臂）
   ```
   # 三个变异，每个都必须让某条具名断言变红
   M1: main.cpp 把 draw.color[3] 恒写 1.0f        -> 断言 3 的 CLOAK_INSTANCES 必须为 0 -> 红
   M2: 去掉 BucketKey 的 blendMode 维度            -> 断言 3 的 CLOAK_INSTANCES 掉回 0（同 bucket 合并）-> 红
   M3: entity.cpp:1024 忽略 instanceAlphaBlend     -> 断言 4 的 BBOX_DIFF 必须为 0 -> 红
   assert_eq "mutation arm caught at least one named assertion" "$MUT_CAUGHT" "1"
   ```
   依据：`entity-material-check.sh:405/408` 的 `MUTATION-CAUGHT=PASS/FAIL` 输出契约；`outline-check.sh:290-293` 的 `assertion_floor` —— `:293` `only $count assertions reported OK, below the floor $OUTLINE_ASSERTION_FLOOR -- loops that stopped iterating read exactly like a green run (D-72)`。**新门禁必须带 assertion floor**，否则"循环没跑"和"全绿"分不开。

### 5.3 一条额外警告：不要动 `entity-property-lookup-check.sh` 的 pin 来"顺手通过"

若 Q2 的 `readFloatSlot(state, "m_flCloakMeter", ...)` 进了 `entity_model.cpp` 的扫描路径，该门禁的 `propertyComparisons` 会从 19 变化（`entity-property-lookup-check.sh:188`）。**正确处理是让 cloak 读取走 `gameplay_effects.cpp` 那套上层读取（`:41` `readInt` / `:54` `readFloat`），完全不碰 `entity_model.cpp` 的计数单元** —— 这样 `entity-property-lookup-check.sh` 零重钉。`entity_model.cpp:28-34` 的注释已经把"不要为了通过而重钉"写死了。

---

## 6. 建议

### 6.1 工作量档位：**中**

拆分：

| 子项 | 档位 | 说明 |
|---|---|---|
| 渲染侧（Q3 的 #1-#4） | **小** | CPU 侧 4 处改动，不动着色器 / 不动 GPU 布局 / 不动 blend state；约半天到一天（含自测） |
| alpha 来源（读 netvar → 写 color[3]） | **小** | 走 `gameplay_effects.cpp` 上层读取，2 行 + 一段 `main.cpp` 分支 |
| `cloak-check.sh` 新门禁 | **中** | 6 条断言 + 3 个变异臂 + assertion floor + 注册；参考 `outline-check.sh` / `entity-material-check.sh` 体量（各 400+ 行） |
| **素材：一份确证带 `TF_COND_STEALTHED` 的 POV** | **大（外部依赖）** | 这是真正的不确定性。现有两族 + 动作专录全部零出现（`SPY-OFFHAND-2026-12-06.md:277`）。需要重新录制/采集。 |
| **公式出处 `CalcPlayerCloakAlpha`** | **中（外部依赖）** | 需拿到 `[S]` 出处；拿不到就按 `:22` 标 UNVERIFIED 并停手 |

### 6.2 做 / 不做 / 先补什么

**建议：现在不做实现，先补两件前置。**

理由：三件套的第 ② 项（ON 态真实触发）在现有素材上**结构性不可达成**；渲染侧改动虽然很小，但做完也只能停在 `wip/*` 分支，违反 `:20` 就会被 lead 打回。

**推荐路径（按序）：**

1. **先补素材**（阻塞项）：采集/获取一份确证带 `TF_COND_STEALTHED` 的短 POV，用 `demo_open_probe --scan --fx-census` 确认 word-0 出现 512。按 `SPY-OFFHAND-2026-12-06.md:302-310` 的建议，可顺带在 `native/tools/demo_open_probe.cpp:2293-2321` 之后加一个原始条件边打印块（结构体 `DemoFxCondEdge` 已就绪，`native/include/demo_tick_audit.h:260-271`）。
2. **再补公式出处**：拿到 `CalcPlayerCloakAlpha`（或等价的 `[S]` 出处）；拿不到就只做"alpha 由外部常数驱动、常数标注 UNVERIFIED"，**不写进默认行为**。
3. **然后才是渲染侧**（Q3 的 #1-#4，小档位）+ `cloak-check.sh`（中档位），全程在 `wip/*` 分支。
4. **门禁 ② 的合规写法**：ON 态必须由**真实 demo 的隐身状态**驱动，命令行强制注入只能作为**变异臂/负控**，不能当作 ON 态验收（否则就是 `:19` 点名的"NOT RUN 蒙混过关"）。

**如果 1、2 都拿不到**：建议**不做**，在 `MASTER-TASKLIST.md` 的 §20 项下把状态写成"BLOCKED：缺 stealth 素材 + 缺公式出处"，并把本报告的 Q1/Q3 结论作为"基础设施已就绪"的记录留档 —— 渲染侧通道其实已经通了，缺的从来不是渲染能力。

---

## 7. 证据索引

### Q1
| 结论 | 出处 |
|---|---|
| 属性 dump 存在且含 676 项 | `evidence/wear39-wearable-scan/props-entity-2-owner-player.txt:3`、`:4` |
| `m_flCloakMeter` 是 Float 且恒 100 | `props-entity-2-owner-player.txt:245`；`evidence/gate-unblock-2026-11-22/probes/d4-props-e2.txt:242` |
| `m_nPlayerCond` 恒 0 | `props-entity-2-owner-player.txt:288`；`d4-props-e2.txt:285` |
| `m_bFeignDeathReady` 存在（无 `m_bFeignDeath`） | `props-entity-2-owner-player.txt:236`；`d4-props-e2.txt:233` |
| `m_flInvisChangeCompleteTime` / `m_flStealthNextChangeTime` | `props-entity-2-owner-player.txt:251`、`:302`、`:303` |
| `_condition_bits` / `m_pProvider` | `props-entity-2-owner-player.txt:211`、`:212`；`d4-props-e2.txt:208`、`:209` |
| dump 产出代码 / CLI / 类型枚举 | `native/tools/demo_open_probe.cpp:2865`、`:1017`；`native/include/demo_header.h:67` |
| `TF_COND_STEALTHED` 在 word-0 零出现 | `docs/reports/SPY-OFFHAND-2026-12-06.md:277`（词表 `:262-272`） |
| `TF_COND_` 在 native/ 只出现三次 | `SPY-OFFHAND-2026-12-06.md:286-292`；`native/src/demo_header_entity.cpp:634`；`native/tools/demo_open_probe.cpp:2331`；`native/src/demo_tick_audit.cpp:686` |
| 条件位读取现成代码 | `native/src/gameplay_effects.cpp:41`、`:54`、`:380`、`:406`、`:410`；`native/src/demo_tick_audit.cpp:310` |
| `m_bDisguiseWearable` 与隐身无关（饰品） | `props-entity-373-wearable.txt:76`；`props-entity-429-wearablevm.txt:76`；`props-entity-431-wearable.txt:76` |

### Q2
| 结论 | 出处 |
|---|---|
| `suffixEndsWith` 机制 | `native/src/entity_model.cpp:35-40` |
| `findProperty` 全表线性扫描 + preferCandidate | `native/src/entity_model.cpp:81-98`、`:100-102` |
| `exclusiveRank` / `preferCandidate` | `native/src/entity_model.cpp:42-52`、`:54-79` |
| `readIntSlot` 存在 | `native/src/entity_model.cpp:211-217` |
| **`readFloatSlot` 已存在（无需新增）** | `native/src/entity_model.cpp:219-225` |
| `readFloatSlot` 现有调用点只有两处 | `native/src/entity_model.cpp:803`、`:810` |
| `propertyComparisons` pin 与重钉风险 | `entity-property-lookup-check.sh:176`、`:188`；`native/src/entity_model.cpp:28-34` |

### Q3
| 结论 | 出处 |
|---|---|
| 实例记录带 alpha | `native/include/native_renderer.h:485` |
| alpha 原样上传 GPU | `native/src/native_renderer_entity.cpp:938-941` |
| GPU 记录 128 字节已满 | `native/src/renderer_internal.h:148-160`、`:166-168` |
| 着色器透传 alpha（零改动） | `native/src/native_renderer_shaders.cpp:985`、`:988`、`:1014`、`:1020`、`:1064`、`:1076`、`:1086`、`:1088` |
| alpha blend / depth 写关闭 state 已存在 | `native/src/native_renderer.cpp:835-839`、`:840-851` |
| **`range.translucent` 唯一赋值点且只看材质** | `native/src/native_renderer_entity.cpp:1024` |
| range 覆盖整个 bucket（同模型分不开） | `native/src/native_renderer_entity.cpp:1004-1005`、`:655-670`、`:985-995` |
| 两趟 opaque/blended 已实现 | `native/src/native_renderer_frame.cpp:2220`、`:2222` |
| blend/depth 选择点 | `native/src/native_renderer_frame.cpp:2259`、`:2264`、`:2265` |
| range dump 通道 | `native/src/native_renderer_frame.cpp:2238-2244` |
| alpha 注入点（玩家/道具颜色块） | `native/src/main.cpp:19080-19130` |
| 饰品/挂件继承 body alpha | `native/src/main.cpp:20998-21003`、`:21107` |
| id pass 强制 alpha=1 | `native/src/native_renderer_entity.cpp:945-962` |
| outline pass 在 entity pass 之后 | `native/src/native_renderer_frame.cpp:2315`；`native/include/entity_overlay.h:4` |
| 材质级 translucent（对比项） | `native/src/vmt_material.cpp:315`；`native/src/native_renderer_world_material.cpp:402-403` |

### Q4
| 结论 | 出处 |
|---|---|
| 未获得公式 | `CalcPlayerCloakAlpha` 源码未取得（grep.app 被拦 / wiki raw 被拦 / 检索无果） |
| 定性时间（外部参考、未在本仓库验证） | `https://wiki.teamfortress.com/w/api.php?action=parse&page=Cloak&prop=wikitext&format=json` |
| 禁止无出处常数 | `docs/reports/MASTER-TASKLIST.md:22` |

### Q5
| 结论 | 出处 |
|---|---|
| 三件套定义 | `docs/reports/MASTER-TASKLIST.md:18`、`:19`、`:20` |
| 两族 pin 具体值 | `docs/reports/MASTER-TASKLIST.md:40` |
| 门禁注册规则 | `gate-registry-check.sh:1-40`（`:13-14`） |
| 断言函数与 floor | `outline-check.sh:290`、`:293`、`:297`、`:304`、`:311`；`entity-material-check.sh:90` |
| MUTATION-CAUGHT 输出契约 | `entity-material-check.sh:405`、`:408`、`:413`、`:415` |
| 负控开关先例 | `native/src/main.cpp:392`、`:6076-6081` |
| IDENTITY 断言写法先例 | `outline-check.sh:11`、`:41` |
| 同类新门禁先例 | `docs/reports/MASTER-TASKLIST.md:236`（viewmodel-switch-check.sh）、`:253`（bullet-tracer-check.sh）、`:269`（crosshair-check.sh）、`:276`（settings-panel-check.sh） |

---

*本报告由 w14-cloak 生成，全程只读。仓库 `D:/TF2_Native_Worktrees/t117-merge` 未发生任何文件改动、git 操作或构建/门禁运行。*
