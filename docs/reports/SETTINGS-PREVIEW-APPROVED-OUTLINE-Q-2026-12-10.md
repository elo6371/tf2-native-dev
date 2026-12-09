# 设置预览通过 + 透视默认键 Q（2026-12-10 00:56 所有者裁决）

1. **UI-S1 设置窗口**：预览 `artifacts/ui-design/settings-timeline-preview-2026-12-09.html` 通过，按稿实现（D2D 自绘；7 个分类；即时生效写 settings.ini；单项恢复默认；搜索；快捷键整表录入，冲突可交换；UiPalette `ui_d2d.cpp:162-171`）。合并现有"功能设置…"与"设置 · 显示与快捷键"（`settings_panel.cpp:690-701, 816`）。"画质档"一行仍随 §28 待决项（固定画质 / 保留低配档）处理。
2. **UI-S2 透视默认键 = Q**：注册值已是 Q（`main.cpp:2909`），不改。要改的是三处显示：
   - 菜单项默认键 `"H"` → `"Q"`：`ui_shell.cpp:503`、`ui_shell.cpp:611`；
   - 提示文字 `ui_strings.cpp:64`：`H：HUD` 改为 `Shift+H：HUD`（HUD 实际注册 Shift+H，`main.cpp:2908`），并加 `Q：透视`。
   - 验收：菜单、提示、注册值、设置页快捷键表四处一致；按 Q 切换透视，trace 有对应 action 行；`ui-shell-check.sh`、`settings-panel-check.sh` 通过。
3. 时间轴（TL-1/TL-2）按预览第二页实现，仍按原依赖：TL-1 在 TL-0 后，TL-2 在 DET-1 后。
