# CA-02c 消费者接入方案（F-owned，2026-12-01 规划）

> 目标：每个实体每帧评估一次插值位姿，所有消费者读同一份；默认关时逐字节不变。
> 依据：`docs/reports/REMAINING-TASKS-CODE-AND-RUNBOOK.md` §1.6、`native/include/entity_interp.h`（核心已合入）、`A-CA02C-INT` 只读审计。

## 0. P0 前置：行读取器与 `extractTransform` 不等价（必须先修）

- `native/src/entity_transform_track.cpp:47-63` `readTransformOrigin`：`VectorXY` 把 `out[2]=0`，从不读 `m_vecOrigin[2]` 兄弟；`extractTransform`（`native/src/entity_model.cpp:97-127`）会读。
- 同一读取器只按 `lastWriteTick` 排序；`extractTransform` 用 `exclusiveRank` + 名字破同 tick（`entity_model.cpp:58-65`）。
- `readTransformAngles`（`:65-98`）用 `findPropertySuffix`（unordered_map 首匹配），不是 `preferCandidate`。
- 若不修，写回会把所有玩家 z 打到 0，或选到陈旧的 Local/NonLocal 槽（~4000 u 跳变）。
- 修法：两个行读取器改用 `preferCandidate` 排序（tick, Local<plain<NonLocal, 字典序），并像 `readVectorProperty` 一样补 `[2]` 兄弟。只改 ON 态值；现有 CA-02b 门禁只数 bracket，抓不到这个，需在探针里补值对拍。

## 1. 每实体一次评估的插入点

`native/src/main.cpp:15104` 与 `:15105` 之间（snapshot 已填充、第一个位姿消费者之前）：
守卫 `if (interpLimits.enabled && sceneTickResolved && sceneTickKnown)`，跳过 `classId < 0`，遍历 `currentEntityStates`（slot == index）。

## 2. 分数 tick

`playback_control.h` 公开区（`view()` 旁）加：

```cpp
double fractionalTick() const {
  return static_cast<double>(cursorTick_) + (reverse_ ? -accumulator_ : accumulator_);
}
```

场景 tick 映射用 `packetServerTicks`/`packetServerTickKnown` 在相邻 packet 间线性插值；paused/seek 得 t=0。

## 3. Bracket API（不二次回查）

- 在 `EntityInterpIndex` 加 `byEntity`（entityIndex -> series ids），pass 1 填充（`entity_interp_view.cpp:80-89`）。
- 抽出 `resolveBracket(...)` 供 `interpolatedTransform` 与新 API 共用；`interpolatedTransform` 最终 blend 不变（保住 69 断言）。
- 新 API（`entity_interp_view.h`）：

```cpp
struct EntityInterpBracket {
  bool valid=false; const char* reason="no-series";
  std::int32_t tickA=-1, tickB=-1; double frac=0.0;
  bool hasOrigin=false, hasAngles=false;
  InterpPose prev, curr;   // hold 时 prev==curr
};
EntityInterpBracket entityInterpBracketAt(const std::vector<EntityTransformSample>&,
    const EntityInterpIndex&, std::uint16_t, double sceneTick,
    const EntityInterpLimits&, const EntityInterpDeathQuery* = nullptr);
std::string formatEntityInterpBracketTrace(const EntityInterpBracket&);
```

语义：无 series/越界/歧义 -> `valid=false`（保留 snapshot）；无后续行 -> hold 该行；span<=0/dormant/parent/speed/gap>max -> hold earlier；合法对 -> prev/curr + frac∈(0,1)。`hasOrigin/hasAngles` 按通道。

## 4. 写回（推荐 (a)）

在 `native/include/entity_model.h` 增 `applyInterpolatedPose(EntityState&, const float origin[3], bool, const float angles[3], bool)`：按 `extractTransform` 同一排序覆盖同一批槽；origin 写 winning `m_vecOrigin`（Vector xyz；VectorXY xy + `[2]`）；angles 写 `m_angEyeAngles` 向量或 `[0]/[1]` 或 `m_angRotation`；保留整型槽（四舍五入）。不改 `lastWriteTick`。
安全性：`queryEntitySnapshotAtOrBeforeTick` 每次调用都从 checkpoint 重新赋值 `states`（`demo_header_entity.cpp:515,528`），写回不会泄漏到下一次查询；只动 origin/angles。

## 5. 开关（默认关）

- `main_cli.h` 加 `g_cliEntityInterp` / `g_cliEntityInterpTrace`，表项 `--entity-interp on|off`、`--entity-interp-trace on|off`。
- scan 前（`main.cpp` ~:6634）：`--entity-interp on` 时 arm `entityTransformLimits.enabled` 与 `setEntityDormantEnabled`。
- scan 后（~:6645）：`buildEntityInterpIndex(...)`，设 `interpLimits.enabled/trace`，打印 `interp: index rows=… series=…`。
- tickRate 已知后（~:9723）：`interpLimits.tickIntervalSeconds = 1/tickRate`。
- OFF：不 arm、不建索引、`interpLimits.enabled=false`，整段零读写零 trace。

## 6. 验证（复用现有门禁）

1. 探针：`entity_interp_probe --self-test`（54）、`entity_interp_view_probe --self-test`（69）、`--red-invalid-parent` 必红、`ca02b-entity-interp-check.sh` 全量。
2. OFF 两族 pin SAME（alpha 64161 `ea5ac37e…` colors=29883；beta 26866 `605c78ea…` colors=26637）。
3. ON 触发：选一个「scene tick 落在两行之间」的 tick，`--entity-interp on --entity-interp-trace on`；trace 有 `src=lerp frac>=0.05`，BMP 与 OFF 不同，`frame-validity-gate` VALID，玩家 z 不为 0（钉住 P0）。
4. 变异：M1 强制 `frac=0` -> ON 等于 OFF（红）；M2 删 `interpLimits.enabled` 守卫 -> OFF pin CHANGED（红）；M3 回退行读取器 z 兄弟/排序 -> 玩家 z≈0（红）。
5. 回归：`verify-entity`、`class-pose-family`、`attach-weapon-budget`、`spectate`、`minimap`、`brush-entity`、以及 verify-all step 13/26/27。

## 7. 风险

- P0 行读取器对等是硬前置。
- 写回改 snapshot 的 origin/angles，已核实非位姿逻辑不读这两类字段。
- 第一人称 eye 来自 camera row，可能与身体分数位姿有小的眼/身错位（N12-C 固有）。
- scene 更新按 tick 门控，插值每 scene tick 采样一次；帧内亚 tick 平滑不在本次范围。
