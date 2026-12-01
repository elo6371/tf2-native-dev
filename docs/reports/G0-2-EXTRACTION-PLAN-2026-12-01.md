# G0-2 搬迁方案（2026-12-01，HEAD 167f569c 只读实测）

> **状态：方案已获所有者批准（2026-12-01），作为下一窗口第一项执行。** 所有者逐条核对了双参调用、`PostQuitMessage+continue` 边界、`kFollowQueueMax` 跨 TU 约束与 `CameraEyeStats` 位置，确认无误；按其要求，G0-2a 完整走完 §6 的验证链后再进 G0-2b，不追加条件。拆成两个窗口执行是为了避免 37 字段 + 退出控制流 + 门禁改造中途断档。

> 依据 `docs/G0-1-DESIGN.md:275-310` 与真实代码。设计里的行号在 HEAD 有偏移，以下为实测范围。**实现必须与 `quiet-capture` 门禁修复同一提交**（见 §4）。

## 1. 四个搬迁块（实测）

| 块 | 范围（main.cpp） | 函数 | 控制流 |
|---|---|---|---|
| A 捕获武装 | `19892-19998`（含 19954-19997 T105 tint 轨迹） | `armCapture(CapturePlan&)` | 无；仅 fallback-key 循环 `break` 原样搬 |
| B 捕获读数/退出 | `20211-20297` | `reportCapture(CapturePlan&) -> {outcome,exitCode}` | `PostQuitMessage(16)+continue`、`PostQuitMessage(0/16/17)+continue` 必须变成返回值，由调用方 `continue` |
| C 退出摘要 | `20358-20568`（`20346-20347` 的 `writeMetrics` lambda 不搬） | `printExitSummaries(const ExitSummaryInputs&)` | 无 |
| D 相机眼统计 | `20584-20612`（`runShutdownPersistence` 与 `g_renderer=nullptr` 尾不搬） | `printCameraEyeSummary(const CameraEyeSummaryInputs&)` | 无 |

边界：`capture: frame`/`pane:`/`panes:`（20154-20210）留在 main；`lastFrame=now` 留在 main；设备错误策略（20319-20344）留在 main。

## 2. 新文件与签名

- `native/src/capture_export.{h,cpp}`：`struct CapturePlan`（27 个字段，**可变量必须是引用**：`captureArmed/captureRequested/captureSequenceFailed/captureFramePath/captureSequenceIndex/captureTick`；`renderedFrames/entityIdOverflow/tint 计数`也必须引用，否则一次性 plan 会打印旧值）；`struct CaptureReadings` 以 `std::function` 持有四个 `[&]` lambda（`writeViewModelReading/traceWorldFaces/traceWorldClipCapture/traceWorldHoles`，**不搬**）；`CaptureOutcome`；`armCapture/reportCapture/captureExitCode`。
- `native/src/diagnostics.{h,cpp}`：`CameraEyeStats` 类型从 main.cpp `909-926` 搬入头文件（对象 `g_cameraPovEyeStats/g_cameraRelayEyeStats` 留在 main，按 const 引用传入）；`ExitSummaryInputs` 37 个字段（见方案报告），`printExitSummaries/printCameraEyeSummary`。
- CMake：`native/cmake/tf2-product.cmake` 在 `main_shutdown.cpp` 后加两个源文件；main.cpp 在 `main_camera.h` 旁加两个 include。

## 3. 调用点替换

- A：整块换成 `armCapture(capturePlan);`（plan 在 `while (running)` 之前构建一次，字段全为引用/句柄）。
- B：换成 `const auto r = reportCapture(capturePlan); if (r.outcome == CaptureOutcome::Exit) { PostQuitMessage(r.exitCode); continue; }`，后接原 `lastFrame=now; continue;`。
- C/D：构建输入结构体后调用；C 在 `writeMetrics(metricsEnd,true)` 之后、`runShutdownPersistence` 之前；D 在 `runShutdownPersistence` 之后、`g_renderer=nullptr` 之前。

## 4. 门禁修复（同提交，两个既有缺陷）

1. `quiet-capture-check.sh` m3 的 find 文本是单参 `renderer.requestFrameCapture(captureFramePath.wstring());`，HEAD 实际是双参（`..., captureDepthPath.wstring());`）——**现在就已经 PATTERN NOT FOUND**。
2. 脚本只有一个全局 `MUTABLE=native/src/main.cpp`；m1/m2/m4 仍打 main.cpp，m3 搬家后必须打 `capture_export.cpp`。给 `mutation_case` 增加源文件参数/`CASE_FILE`，备份/哈希/恢复按文件；最终 `SOURCE-RESTORED` 同时检查两个文件。
3. 新 m3 锚点（缩进 8→4）：
   find `    renderer.requestFrameCapture(captureFramePath.wstring(), captureDepthPath.wstring());\n    captureArmed = false;`
   replace 前置 `if (IsWindowVisible(window))`（`window` 已是 armCapture 别名；不要用不存在的 `hiddenWindow`）。

## 5. 风险要点

- 四个 `[&]` lambda 依赖数百个 wWinMain 局部，G0-2 不搬，只包 `std::function`。
- 匿名命名空间的 follow/spectate/camera 计数与 `kFollowQueueMax` 不可跨 TU 命名：按值/引用传入，不搬定义。
- `/W4 /WX`：所有别名/参数必须使用；引用成员无默认初始化，聚合初始化顺序必须与声明一致。
- 退出决策必须留在调用方：callee 不能 `continue`，正常返回会执行 `lastFrame=now`，改变帧记账。
- 顺序约束：`hud: draw` → `hudtext:` → viewmodel → faces → clip → holes → `draw: end` → sequence 重武装 → sequence done/退出；H13 在 `renderer.shutdown()` 前，眼统计在其后、`g_renderer=nullptr` 前。
- 设计文档里的 `capture: summary` 在 HEAD 不存在；字节对拍用真实行：`capture: armed/wrote/sequence *`、`draw: end`、`mode: summary`、`camera: eye summary`。

## 6. 验证

G0-2a（capture）：`build-target` → `warn-check` → alpha/beta pins SAME → `frame-capture-check`（+`--mutation`）→ `quiet-capture-check`（+`--mutation --device`）→ `quality-audit-check` → `build-identity-check` → `audit-tree`；并把搬移前后的 capture 轨迹行（去时间前缀）逐字节对拍。

G0-2b（diagnostics）：先保存 G0-2a 的 exe，用它在 alpha/beta 两族抓 `frame.trace`；G0-2b 构建后再跑同样两族，比较退出摘要行（`mode: summary`、`audio: *`、`camera: summary/eye summary`、`spectate/follow/camera: director/bookmark`、`playback: summary`、`keys: *`）逐字节一致。

pins 驱动 `repin-two-families.sh` 的默认 `GUARD` 路径在本工作树不存在：设置 `GUARD` 为有效 `bmp_guard.py`，或按驱动头部的 argv 直接抓帧并比对两个 sha。
