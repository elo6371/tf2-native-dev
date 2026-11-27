# R1-c 追踪相机：玩家版 + HLTV D-48 补测（2026-11-27）

状态：自测完成；未接产品；native/src/main.cpp 零改动；未提交 commit；**未交 C，先给 lead 过目**。

## 1. 范围与边界

- 本件只做 R1-c 的纯数学与独立单测，不接产品（接线是 R1-d）。
- 两个版本并存：
  - STV / HLTV 版沿用已交付的 `native/include/hltv_camera.h` / `native/src/hltv_camera.cpp`，本件只补 D-48 单测，不改实现。
  - 玩家版新增 `native/include/player_camera.h` / `native/src/player_camera.cpp`，供 POV / 玩家追踪相机使用。
- 两版都不依赖 R1-b 的 `collision_world`：碰撞扫掠通过替身回调注入，单测不链接 BSP 或 CollisionWorld。
- 不占锁、不需要构建窗；编译只在 `.scratch/r1c-build` 下进行（D-43 只把“对 main.cpp 跑 /Zs”算构建）。

## 2. 玩家版（[S] c_baseplayer.cpp:1430-1576）

### 2.1 公开 API

```cpp
namespace tf2::native {
struct PlayerChaseParams {
  float targetOrigin[3];   // GetObserverCamOrigin()
  bool targetAlive;
  bool targetDucking;
  float modelScale;
  bool targetAnimating;    // GetBaseAnimating() != null
  bool isTrain;
  bool isBossNextBot;
  float viewPitch, viewYaw, viewRoll;
  float frameTime;
  float previousDistance;
  float previousEyeOrigin[3];
};
struct PlayerChaseResult {
  bool ok, traceCalled, blocked;
  float distance, eyeOrigin[3], pitch, yaw, roll;
  float viewOffset[3], forward[3], fraction;
  float traceStart[3], traceEnd[3], traceWallHalfExtent;
  std::uint32_t traceMask;
};
bool calcPlayerChaseCamera(const PlayerChaseParams&, PlayerChaseTraceFn, void*, PlayerChaseResult&);
}
```

### 2.2 逐行对应

| [S] 行 | 实现 |
|---|---|
| c_baseplayer.cpp:1430-1454 | `playerChaseViewHeight()`：活着站立 72、蹲 45、死亡 14，均乘 `modelScale`；死亡优先于蹲 |
| 1482-1484 | `origin = targetOrigin + (0,0,viewHeight)` |
| 1525 | `distance = previousDistance + frameTime * 48.0f` |
| 1527-1534 | min 16 / max 96；火车 max *= 2.5 |
| 1536-1546 | `targetAnimating`：min/max 乘 modelScale²，且 distance = max |
| 1548-1553 | boss nextbot：max *= 2.5，且 distance = max |
| 1555 | clamp 到 [min,max] |
| 1557-1561 | `AngleVectors`（pitch/yaw），`viewpoint = origin - distance*forward` |
| 1566 | 一次 `UTIL_TraceHull(origin, viewpoint, WALL_MIN, WALL_MAX, MASK_SOLID)`，注入回调 |
| 1569-1573 | fraction<1 时用 endpos；distance 重新按“origin 到入参 eyeOrigin”计算（源码用的不是刚算出的 viewpoint） |
| 1575-1576 | 输出 viewpoint 与 viewangles；fov 不建模，调用方自行 GetFOV |

常量取自 [S] c_baseplayer.h:61-63（16/96/6）与 [S] c_baseplayer.cpp:1525（48/s）。视线高度取自 [S] tf_gamerules.cpp:1068-1082（72/45/14，class-independent）。

### 2.3 单测结果：102/102 PASS

新增 `native/tools/player_camera_test.cpp`，一个替身 trace，覆盖：

| 判据 | 覆盖 |
|---|---|
| **fraction=0.3 时退到 30%** | fraction=0.3 时 eye 落在 origin→期望视点的 30%（x=100-28.8），blocked=true、fraction=0.3；同时验证 distance 按源码 1572 行取 `|origin-previousEyeOrigin|`，不是 28.8 |
| **距离落在 16..96** | 非动画目标 prev=0→16；prev=1000→96；prev=10、dt=0.1→16；prev=50、dt=0.1→54.8；动画目标→96；scale 2 动画→384（源码分支，单独注明超出基础区间） |
| **无墙时点落在视线直线上** | eye-origin 与 forward 叉积三分量=0，点积=-96；trace 请求与输出同点 |
| 扫掠参数 | 半边长 6、mask 0x0200400B、每帧正好一次 trace |
| 视线高度 | 72 / 45 / 14；dead 覆盖 duck；modelScale 0.5/2 |
| 分支 | 火车只放宽 max、不 snap；boss 非动画仍 snap 240 |
| 失败关闭 | trace 为空、返回 false、fraction 越界均不返回 ok 位姿 |
| 可复现 | 同输入两次调用逐位相等 |

测试输出：

```
SELFTEST=PASS 102/102 passed
```

### 2.4 玩家版限制

- `viewPitch/viewYaw/viewRoll` 由调用方给定；[S] c_baseplayer.cpp:1488-1505 的 OBS_MODE_IN_EYE / IsLocalPlayer / engine->GetViewAngles 分支不在本层，留给 R1-d。
- `previousEyeOrigin` 必须是调用方传进 CalcChaseCamView 的现场值；源码 1572 行用它重算 blocked distance，不能用刚算出的 viewpoint 替代。
- 实体过滤（跳过 target / NPC / player）在 R1-b/R1-d 的 trace 实现中处理；本层只发一次扫掠请求。
- 未接产品、未改 CMake、未动 main.cpp。

## 3. HLTV D-48 补测（不改 R1-b 实现）

### 3.1 现有 1065/1065 已覆盖

`native/tools/hltv_camera_test.cpp` 的 7 组覆盖了：

- 96 常量、distWanted、distApplied/lastAfter 的样本值；
- 墙把距离拉到 10（小于 16，证明无 16 下限）后按 32/demo 秒恢复；
- 72/45/14 高度、dead pitch 15、alive pitch 0、roll=0、yawSource=eye；
- 目标切换重置 m_flLastDistance=96；
- dt=0 冻结、非法 tickRate；
- 通用 Hold/Skip/Seek/startSolid/invalid-trace 失败关闭。

### 3.2 差集与新增覆盖

新增 `native/tools/hltv_camera_d48_test.cpp`，不修改 R1-b 的 hltv_camera.h/.cpp/test，补了 4 组（下表拆成 5 条断言）：

| 缺口 | 新增断言 |
|---|---|
| 现有只断言 distTrace=96，没有证明扫掠请求本身是 96 长 | 记录 trace 的 origin/end，断言 `|end-origin|=96`；同时 targetEye 到 end 正好 96 |
| `m_flOffset=0` 没有可观察断言 | trace start 必须等于 targetEye（z=targetOrigin+72），即 start-targetEye=0；任何非零 offset 都会让该断言失败 |
| `distApplied` 与 `lastAfter` 只在样本点比较 | 墙 10→42→74→96 连续四帧，每帧断言 `distApplied==lastAfter`，且 0<=applied<=96；验证 applied 就是 m_flLastDistance |
| 现有 hold 用例没有把目标标成 alive，也没证明本帧不扫掠 | alive=true + Hold：eye 位姿逐位不变、lastDistance 不变、trace 调用次数不增加、输出 chase-hold；下一帧 dt 只前进 1 tick |
| 非零 yaw 与 pitch/roll 行没有在同一帧同时验证 | alive yaw=123：pitch=0、roll=0、y=123 同时成立；dead 仍 pitch=15/h=14 |

### 3.3 结果

```
SELFTEST=PASS 73/73 passed      (新增 D-48 补测)
SELFTEST=PASS 1065/1065 passed  (原 R1-b HLTV 测试，重跑确认未回退)
```

## 4. 已知差异：in-eye 72/45 与 POV origin+viewOffset

- in-eye / 玩家追踪相机按 [S] `g_TFViewVectors` 固定常量抬眼：站立 72、蹲 45、死亡 14（[S] tf_gamerules.cpp:1068-1082）。HLTV 版同样使用 72/45/14。
- POV 路径用 demo 属性流里的 `origin + m_vecViewOffset[2]`，产品在 `native/src/main.cpp:780-786`、`:1008-1013`、`:1292-1294` 对 offset 加 `(0, 300]` 拒绝门；每类值约 Scout 65、Soldier/Demo/Pyro/Engineer 68、Sniper/Medic/Heavy/Spy 75，蹲下 45（`native/src/main.cpp:1137-1143`，[S] tf_gamerules.cpp:1084-1099）。
- 因此存活站立时 in-eye 72 与 POV 的 65..75 最大差 **7 u**（Scout 65 vs 72）；蹲下两者同为 45，差 0。死亡路径 POV 不加 offset，不能用 14 直接对齐比较。
- 两者**不互相校准**：R1-c 不把 POV 的 netprop offset 灌进追踪相机，也不拿 72/45 去改 POV 的拒绝门。本件未改任何产品行为。

## 5. 交付文件与 sha256

| 文件 | 行数 | sha256 |
|---|---:|---|
| `native/include/player_camera.h` | 88 | `4b4ef5309b18d3c2818a1722884826bb5cf6bb817db5011bee774c53cf4afc98` |
| `native/src/player_camera.cpp` | 158 | `586fe66463df92ac117b4bacf8a5860aeedd821e74bc63351d9c89b5361bbcfe` |
| `native/tools/player_camera_test.cpp` | 344 | `c556c9fed55d2bef91c981edb3f808e94d28be59505f472d37b039690be0bb12` |
| `native/tools/hltv_camera_d48_test.cpp` | 306 | `6a3f628727b1704baedc975a4fdc78c045bf4f28ab6498355bf794d382874632` |
| `native/docs/R1C-PRODUCT-VERIFICATION-20261127.md` | 169 | 本文件 |
| `.scratch/a1d/r1c/R1C-PLAYER-CAMERA-20261127.patch` | 920 | `bd70f38e685d3a5bcf86bfa00754926c39b11286e606f2191760b7c985905235` |

该 patch 在 t108 上执行 `git apply --check --cached`，RC=0。

R1-b 文件未动，sha 与上批一致：`hltv_camera.h b3a8a4d8...`、`hltv_camera.cpp 7ad65457...`、`hltv_camera_test.cpp 00ef7c55...`、`collision_world.h d77c73d2...`、`collision_world.cpp bd954833...`、`collision_world_probe.cpp bb41396a...`、`bsp_map.h c0bfcea6...`、`bsp_map.cpp acb253f8...`、R1-b 报告 `5f2c8812...`。

## 6. 实测命令与输出

构建脚本（scratch，不进产品）：`D:/TF2_Native_Worktrees/t117-merge/.scratch/a1d/r1c/run-r1c-test.bat`。

```
player_camera.cpp
player_camera_test.cpp
正在生成代码...
SELFTEST=PASS 102/102 passed
hltv_camera.cpp
hltv_camera_d48_test.cpp
正在生成代码...
SELFTEST=PASS 73/73 passed
hltv_camera.cpp
hltv_camera_test.cpp
正在生成代码...
SELFTEST=PASS 1065/1065 passed
BUILD_TEST_OK
```

`git diff -- native/src/main.cpp` 为空（0 B）；未 commit。

## 7. 未做 / 下一步

- 不接线、不占锁、不改 CMake、不改 main.cpp；R1-d 再把玩家版/HLTV 版接到 `setObserverDemoViewWorld`。
- 本件不交 C；等 lead 过目并按顺序派单。
