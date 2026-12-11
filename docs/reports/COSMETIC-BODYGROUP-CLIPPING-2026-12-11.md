# 饰品穿模：玩家默认帽子/耳机没有被饰品隐藏（2026-12-11 13:06 所有者反馈，版本 5975d906）

## 1. 现象
cp_metalworks_f7，cl_douglas（Scout）：饰品帽子与 Scout 自带的帽子、耳机同时画出，互相穿插。

## 2. 根因（出处）
1. **TF2 服务器不把玩家的 m_nBody 发进录像**：`[S] game/server/tf/tf_player.cpp:654` `SendPropExclude("DT_BaseAnimating", "m_nBody")`。所以录像里玩家的 bodygroup 永远是 0（我们代码里也记过"录像里所有玩家 m_nBody = 0"，`main.cpp:19738`）。
2. **客户端自己算 bodygroup**：`[S] game/shared/tf/tf_player_shared.cpp:13000-13016` `RecalculatePlayerBodygroups`：先清零 m_nBody，再依次 `UpdateWeaponBodyGroups(false)` → `CEconWearable::UpdateWearableBodyGroups` → `UpdateWeaponBodyGroups(true)`。
3. **每件饰品隐藏哪些部位来自 items_game.txt**：`visuals { player_bodygroups { hat 1 headphones 1 ... } }`（`[S] game/shared/econ/econ_item_schema.cpp:4358-4371`）；按队伍取 visuals（`econ_item_schema.h:2089-2100`，`GetBestVisualTeamData`）。
4. **应用规则**：`[S] game/shared/econ/econ_entity.cpp:1988-2034` `CEconEntity::UpdateBodygroups`：对每个 player_bodygroups 项，值等于 iState（饰品可见时为 1）才处理，按名字在玩家模型里找 bodypart（`[S] game/shared/animation.cpp:917-933`，大小写不敏感），`SetBodygroup(group, 1)`；另外样式的 `additional_hidden_bodygroups` 也隐藏（`:2021-2034`）。
5. **SetBodygroup 算法**：`[S] game/shared/animation.cpp:868-884`：`cur=(body/base)%nummodels; body = body - cur*base + value*base`；`value >= nummodels` 时不改。
6. **我们**：玩家 draw.body 只读录像的 m_nBody（`main.cpp:19717-19737`），永远 0，所以每个 bodypart 都画第 0 个模型（默认帽子、耳机、狗牌等全显示）。渲染端按 body 过滤子模型的逻辑已有（`model_loader.h:164-165` `selectedForBody`，`native_renderer_entity.cpp:827-829, 1124`），只是没人给它正确的 body。
7. 附带缺口：`item_schema.cpp:153-166` 读 prefab 时没收 visuals，`:187` 只收 `visuals`，没收 `visuals_red` / `visuals_blue`；从 prefab 继承来的 player_bodygroups 会丢。

## 3. 修法（COS-BG）
- [ ] BG-1 `ItemSchema`：解析 `visuals.player_bodygroups.*`、`visuals_red/visuals_blue` 同名块、`visuals.styles.*.additional_hidden_bodygroups.*`；prefab 也收 visuals，按 item → prefab 链合并（item 自身优先）。提供 `playerBodygroups(itemDef, team) -> vector<{name, value}>`。
- [ ] BG-2 新函数 `computePlayerBody(const std::vector<ModelBodyPart>& parts, items...)`（纯函数，放新文件 `player_bodygroups.{h,cpp}`，不进 main.cpp 逻辑）：body 从 0 开始；对该玩家每件**可绘制**的饰品（`cosmeticTable.rows` 中 `renderable && attribution.ownerIndex == 玩家实体`）及当前持有武器的 item def，取 player_bodygroups 中值为 1 的项，按名字（不区分大小写）找 bodypart，照 `animation.cpp:868-884` 置 1。顺序照 `tf_player_shared.cpp:13009-13015`。
- [ ] BG-3 `main.cpp:19717-19737`（F 落刀）：录像 m_nBody 非 0 时仍用录像值（兼容非 TF 实体）；为 0 且开着饰品时用 BG-2 的结果。饰品关闭（`g_cliCosmetics` 关）时保持 0，默认帽子照常显示——与 Source"没装备饰品不隐藏"一致。
- [ ] BG-4 trace：每个玩家每次 body 变化打一行 `bodygroup: ent= class= body= hidden=hat,headphones items=...`。
- [ ] BG-5 不做：样式由属性 542 决定的部分如果录像里读不到，只用 item 默认样式，trace 标 `style=default`。

## 4. 验收
- [ ] 探针：Scout 模型 + 一件 `player_bodygroups { hat 1 }` 的帽子 → body 中 hat 组 = 1；`headphones 1` 同理；值为 0 的项不改；不存在的组名跳过；`value >= nummodels` 不改。
- [ ] 变异：强制 body=0 → 探针必红。
- [ ] cp_metalworks_f7 同一 tick 的 cl_douglas 对照图（改前 / 改后），按目视规则贴对话；另取 Soldier、Medic、Engineer 各一张（这三个职业默认帽子最常被隐藏）。
- [ ] alpha 64161 / beta 26866 两族 pin：两族抓帧默认关饰品时必须逐字节不变；开饰品的门禁带归因重钉。
- [ ] /W4 零新警告，Release 构建通过；修完才能进验收包。

## 5. 实现与复测

- 读取通用及分队 visuals、prefab 继承和默认样式的隐藏声明。接入现有玩家部件选择器，保留录像中的非零 `m_nBody`。饰品模型尚未进入绘制队列时，保留对应的默认部件。
- 播放器目前使用在场可绘制饰品和当前手持武器。录像里的样式属性未接入，切换为收起状态的其他武器也未参与计算。
- `player_bodygroups_probe` 强制返回零时出现 3 项预期失败，恢复计算后 5 项全过。物品规则探针 8 项全过，Release 构建通过。
- Metalworks tick 12799，同一机位抓取 Scout、Soldier、Medic、Engineer 改前改后对照。Scout `cl_douglas` 的 `body=3` 隐藏了 `hat,headphones`，饰品帽保留。Soldier 的 `body=2` 隐藏了 `hat`。
- 关闭饰品后，Snakewater alpha 64161 和 beta 26866 与桌面 `5975d906` 同机位 BMP 逐字节一致。SHA-256 分别为 `bd48218e9824bd433437c203f0ccccfe51fc173f27fe4ea24ff3b310005d6ec4` 和 `222b90fb2f26e572cd00cdff98436aa735c1f5dd00a6bc3ac0961c954ded3f89`。
- 运行中切换饰品的自动化未到达目标播放 tick，尚欠该交互路径的实机验证。
