# 兵种图标路径不一致：根因确认与修复验证通过（状态更新，2026-12-02 11:19）

## 背景
见 `docs/reports/CLASS-ICON-PATH-MISMATCH-2026-12-02.md`（原始候选登记，PM助手发现三方路径不一致，当时仅登记候选、不下结论、不排期）。

## 更新：已由实现方确认根因并在隔离工作树完成修复与验证
`task/class-icons` @ `f3dc4190`（基于 `5a275fe2`，工作树 `t72-class-icons`）。

**根因确认**：原 `resolveClassIcon`（`map_overview.cpp`）5条候选路径全部带 `materials/vgui/hud/` 前缀，在官方 `tf2_misc_dir.vpk`/`tf2_textures_dir.vpk` 命中数为 0；修复前实测 `overview: summary` 为 `classIcons=0 chips=12`（100% 回退字母）。

**修复**：改为4条路径，`[S]` 出处逐条标注（PM助手已核实 `tf_shareddefs.cpp:1907-1928` 的 `g_pszItemClassImagesRed[]` 确实是 `"class_portraits/<name>"` 裸相对路径，VGUI 根为 `materials/vgui/`，与候选登记文档里核实的社区HUD路径一致）：
```
materials/vgui/class_portraits/<name>
materials/vgui/class_portraits/<name>_alpha
materials/hud/leaderboard_class_<short>
materials/vgui/class_icons/class_icon_orange_<short>
```

**验证**（PM助手已核实工作树内 `map_overview.cpp:231-236` 实际代码与 `map-overview-check.sh`/`timeline-hud-check.sh` 脚本结构，均与下表一致）：

| 检查 | 结果 |
|---|---|
| 构建 + warn-check + gate-lint | PASS |
| 两族pin（OFF态） | SAME |
| `map-overview-check.sh` 全量A-G | PASS（233 checks，`classIcons=12 chips=0`） |
| 社区HUD松散VTF覆盖场景 | PASS（`classIcons=12 chips=0`） |
| 变异测试（回退到旧路径） | PASS，门禁正确变红（`MAP-OVERVIEW=FAIL`），恢复后复绿 |
| `timeline-hud-check.sh` | 既有无关失败（`chargeSec` 采样框硬编码漂移，与本次改动无关，已用`track 1192 292 55 3`等实测行确认） |

**本次候选登记的低成本验证建议（原文件里提的"先查trace的chips计数"）已经被这次完整的根因排查覆盖，不需要再单独做。**

## 当前状态：PASS，待F审阅合入
分支 `task/class-icons`（`f3dc4190`）未直接合入 `task/merge-all`，按硬规则等F审阅后落刀。

## 局限
Git commit历史本身（`f3dc4190`、`repin-two-families.sh`的实测SHA）因本机读不到 `D:/TF2_Native_Test/.git`，PM助手未能直接验证；已核实的是工作树内实际代码文件内容与`[S]`出处引用，这两层均确认属实。
