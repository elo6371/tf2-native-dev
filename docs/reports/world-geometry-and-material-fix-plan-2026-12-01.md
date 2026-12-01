# World Geometry（Step 28）与 Material Coverage（Step 29）逐行源码归因与修复方案（2026-12-01 `599d3fe` 同步版）

> **核验基线**：已对齐私有仓库 [elo6371/tf2-native-dev](https://github.com/elo6371/tf2-native-dev)（`task/merge-all` 最新 HEAD **`599d3fe`**，2026-12-01）的最近 10 条提交、最新版 [MASTER-TASKLIST.md](https://github.com/elo6371/tf2-native-dev/blob/task/merge-all/docs/reports/MASTER-TASKLIST.md)、仓库根目录 [world-geometry-hole-check.sh](https://www.google.com/search?q=https://github.com/elo6371/tf2-native-dev/blob/task/merge-all/world-geometry-hole-check.sh)（`d643219`）与 [material-coverage-check.sh](https://www.google.com/search?q=https://github.com/elo6371/tf2-native-dev/blob/task/merge-all/material-coverage-check.sh)（`c5cf6626`），并结合 Drive 快照中的 `bsp_map.cpp`、`world-geometry-hole-account.py`、`world_tile_atlas.h` 逐行核对。
> **当前前置已完成**：Phase 1 全部返工已合入 `task/merge-all`（`LT-3 681cddd`、`LT-4 a05937e`、`LT-2 f021795+47e2a58`、`chase b1f8721`、`D-21 输入迁移与 Step 14 PASS c5cf6626`）。
> **静态分析待证边界**：远端访问 `world_tile_atlas.h` 触发 GitHub 500 未在线打开，`bsp_map.cpp` 最新行号与 Drive 快照可能略有偏移，落刀前在本地树用 `grep -n` 对齐行号。

## 一、Step 28 `world-geometry` 逐行归因（`unexplained=341`、`sky 21% vs >=99%`、`saturated=0`、`seam id 缺失`）

### 1.1 脚本位置与精确判定逻辑
- 脚本位于**仓库根目录** `world-geometry-hole-check.sh`（最近提交 `d643219`，2026-11-28），配套分析器为 `world-geometry-hole-account.py`。
- 在 `world-geometry-hole-account.py:295-360` 中：
  - `missing`（`:319`）：关闭 PVS 与背面剔除（`flat-novis-nocull.bmp`）后仍无世界三角形、且不在 `none.bmp` overlay 中的像素。
  - `sky_mask`（`:297`）：`--world-geometry sky --world-flat --no-world-cull`（绘制 `map.skyTriangles`）涂成 `flat_colour` 的像素。
  - **`unexplained`（`:345-346`）**：`missing[i] and not sky_mask[i]`（既无世界三角形，又无 BSP sky face 覆盖的像素）。
  - **`degenerate`（`:357-358`）**：`1 if (sky_count / total >= 0.99) else 0`，而 `world-geometry-hole-check.sh:920` 硬断言 `degenerate == 1`、`DEPTH_CONTROL` 硬断言 `saturated == 1` 并钉死 `pl_odyssey` 的 `seam id`。

### 1.2 为什么 `sky 21% vs >=99%` / `saturated=0` / `seam id 缺失`？—— 地图契约绑定 `pl_odyssey`，非产品 Bug
- 旧图 `pl_odyssey` 用 360° 大天空盒包裹全图，`sky-faces.bmp` 覆盖 ≥99% 屏幕，`world-geometry-hole-check.sh` 把 `degenerate == 1`、`saturated == 1` 和固定 `seam id` 写死成了硬断言。
- `cp_sultry_b8a` 是正常室内/建筑封边地图，只在头顶与室外开口放 `TOOLSSKYBOX` 面，21% 天空覆盖与 `saturated=0` 完全正常，说明天空掩码与深度图在 `cp_sultry_b8a` 上反而具备有效区分度。

### 1.3 为什么出现 `unexplained=341`？—— 三条精确源码路径
在 `cp_sultry_b8a` 没有 360° 大天空盒兜底的前提下，逐行对照 `bsp_map.cpp` 只有以下三条路径会产生 `missing && !sky_mask`：

1. **路径 A（首要嫌疑）：`bsp_map.cpp:895-967` + `:1086-1092` 跳过非白名单 Brush Entity**
   - `brushClassIsStatic`（`bsp_map.cpp:895-898`）仅放行 `func_brush` / `func_wall` / `func_lod` / `func_illusionary`。
   - 所有 `func_door`（出生点大门）、`func_wall_toggle`、`func_respawnroomvisualizer` 等 brush entity 在 `:1086-1092` 直接 `++map.brushFacesSkipped; continue;`——**既不进 `map.triangles`，也不进 `map.skyTriangles`**。
   - 在 `pl_odyssey` 上背后有 360° 天空盒兜底（`unexplained=0`）；在 `cp_sultry_b8a` 上，透过被跳过的门洞看到未封天空的夹层/虚空，直接露出 `unexplained` 像素。
2. **路径 B：`bsp_map.cpp:1120-1121` 跳过 `SURF_NODRAW` / `SURF_TRIGGER` + `--world-flat` 不画 `prop_static`**
   - `bsp_map.cpp:1120-1121`：`const bool skyFace = (flags & (2 | 4)) != 0; if (!skyFace && (flags & (64 | 128)) != 0) { ++map.facesSkippedNoDraw; continue; }`。
   - 若地图作者在窗洞/门框处放了 `prop_static` 遮挡，背后仅用 `NODRAW` 封边而无 `TOOLSSKYBOX`，纯 BSP 的 `--world-flat` 不画静态道具模型，就会露出 `unexplained` 像素。
3. **路径 C：`world-geometry-hole-account.py:308-317` `overlay` 剔除边界**
   - `none.bmp` 若非纯色清屏或实体边缘存在半透明/抗锯齿像素，可能漏出少量边缘像素被计入 `missing`。

## 二、Step 29 `material-coverage` World 半场失败逐行归因（对齐 `c5cf6626`）

- 脚本位于**仓库根目录** `material-coverage-check.sh`；`c5cf6626` 已修好 `MATERIAL_POV_DEMO` 参数化与三处 `ISO` 行匹配（weapon 半场 `0/0/>=2` 已 PASS）。
- World 半场三条独立红灯核实如下：

| 失败项 | 实测 vs Pin（`599d3fe`） | 精确根因（带行号 / 提交） |
|---|---|---|
| **`input triangles`（+252）** | `242361` vs `242109` | **旧 pin 过期，非回归**。`main.cpp:7658` 与 `world-geometry-budget-check.sh:8` 均记录 T88 恢复 `func_illusionary` 后 `cp_snakewater_final1` 的准确三角形需求为 **`242,361`**；`material-coverage-check.sh` 仍硬编码 `242109`。 |
| **`control budget override 失效`** | `tiles=141 / refused=0` vs `64 / 77` | **双因叠加**：① `material-coverage-check.sh` 第 7/8 节临时 sed 把 `world_tile_atlas.h` 默认 `budgetBytes` 从 `384 MiB` 改成 `210 MiB`，但 `world_tile_atlas.h:35` 写明 3 批纯 albedo 图集总计仅 **`156 MiB`**（`< 210 MiB`）；② 叠加台账缺陷 **`D-51`**（纹理预算下限 384 MiB 静默抬高，或头文件行变更导致 `CONTROL-SETUP=FAIL`）。 |
| **`include face-trace 0/0`** | `0/0` vs `28/28`（`maps/cp_snakewater_final1/tile/floor_tile_004a_5934_-1624_-24`） | **高概率回归，首要怀疑 `b1f8721`**。第 8/8 节执行 `--debug-camera 5934 -1624 96 89 0 --world-albedo --world-face-trace`，结果一行 `gpu: world face-trace` 都没输出。`b1f8721`（`fix(chase): ... one diagnostic-view writer`）刚在 `c5cf6626` 前合入，极可能收敛 `applyDiagnosticView` 时影响了 `--debug-camera` 下的 `--world-face-trace` 触发或输出条件，需优先查 `git show b1f8721`。 |

## 三、可直接落地的修复代码

### 3.1 代码 1：给 `unexplained=341` 像素做只读射线归因（`bsp_map.h` / `bsp_map.cpp`）

在 `BspMap` 中新增**默认关闭、零开销**的 `skippedAuditTriangles`（仅诊断开启，OFF 态逐字节不变），一次性把 341 个 `unexplained` 像素拆成 `skipped-brush（含 classname） / nodraw / prop_static / true_bsp_void` 四桶：

```cpp
// native/include/bsp_map.h（不改现有 BspTriangle 布局）
struct BspSkippedTriangle {
  BspVertex a, b, c;
  std::int32_t faceIndex = -1;
  std::int32_t modelIndex = -1;
  std::string  reason;     // "skipped-brush" | "nodraw" | "hint-skip"
  std::string  className;  // 例如 "func_door", "func_wall_toggle"
  std::string  material;
};

// BspMap 新增字段（仅 parseOptions.collectSkippedForAudit == true 时填充）：
// std::vector<BspSkippedTriangle> skippedAuditTriangles;
```

```cpp
// native/src/bsp_map.cpp（faceIsDrawable(faceIndex) 为 false 处）：
if (!faceIsDrawable(faceIndex)) {
  ++map.brushFacesSkipped;
  if (collectSkippedForAudit) {
    const auto base = static_cast<std::size_t>(faceIndex) * 56;
    const auto firstEdge = read<std::int32_t>(faces, base + 4);
    const auto count = read<std::int16_t>(faces, base + 8);
    std::vector<BspVertex> poly;
    if (count >= 3 && firstEdge >= 0
        && static_cast<std::size_t>(firstEdge) + static_cast<std::size_t>(count) <= surfEdgeCount
        && buildPolygon(firstEdge, count, poly)) {
      const int mdl = (faceIndex >= 0 && static_cast<std::size_t>(faceIndex) < faceModel.size())
        ? faceModel[static_cast<std::size_t>(faceIndex)] : 0;
      const std::string cls = (mdl > 0 && static_cast<std::size_t>(mdl) < modelClassName.size())
        ? modelClassName[static_cast<std::size_t>(mdl)] : std::string("unknown");
      std::array<float, 3> orig{{0.0f, 0.0f, 0.0f}};
      if (mdl > 0 && static_cast<std::size_t>(mdl) < modelHasOrigin.size()
          && modelHasOrigin[static_cast<std::size_t>(mdl)] != 0) {
        orig = modelOrigin[static_cast<std::size_t>(mdl)];
      }
      for (std::size_t i = 1; i + 1 < poly.size(); ++i) {
        BspSkippedTriangle st;
        st.a = {poly[0].x + orig[0],     poly[0].y + orig[1],     poly[0].z + orig[2]};
        st.b = {poly[i + 1].x + orig[0], poly[i + 1].y + orig[1], poly[i + 1].z + orig[2]};
        st.c = {poly[i].x + orig[0],     poly[i].y + orig[1],     poly[i].z + orig[2]};
        st.faceIndex = faceIndex;
        st.modelIndex = mdl;
        st.reason = "skipped-brush";
        st.className = cls;
        map.skippedAuditTriangles.push_back(std::move(st));
      }
    }
  }
  continue;
}

// native/src/bsp_map.cpp（SURF_SKY / SURF_NODRAW / SURF_HINT / SURF_SKIP 过滤处）：
const bool skyFace = (flags & (2 | 4)) != 0;
const bool toolNoDraw = !skyFace && (flags & (64 | 128 | 256 | 512)) != 0;
if (toolNoDraw) {
  ++map.facesSkippedNoDraw;
  if (collectSkippedForAudit) {
    // 同上 buildPolygon 后以 reason = (flags & (256|512)) ? "hint-skip" : "nodraw" 记入 skippedAuditTriangles
  }
  continue;
}
```

### 3.2 代码 2：修 Step 29 `D-51` + 新增 `--world-atlas-budget-mb`（`main_cli.h` / `main.cpp` / `material-coverage-check.sh`）

```cpp
// 1) main.cpp: 移除将显式 atlas 预算静默抬高到 384 MiB 的下限夹紧（D-51）：
//    仅当用户/CLI 未指定且配置为 0 时回落 384 MiB；显式指定值原样传给 WorldAtlasPlanOptions::budgetBytes。
// 2) main_cli.h 预消费区新增 --world-atlas-budget-mb <N>（1..4096，非法值 exit 13，默认 0 = OFF-inert）：
//    if (worldAtlasBudgetMb > 0) {
//      atlasOptions.budgetBytes = static_cast<std::uint64_t>(worldAtlasBudgetMb) * 1024ull * 1024ull;
//    }
```

```bash
# material-coverage-check.sh 两处修正：
# 1) 同步 T88 实测三角形总数（对齐 main.cpp:7658 与 world-geometry-budget-check.sh:8）
assert_eq "input triangles" "${VIS_INPUT:-<none>}" "242361"

# 2) 第 7/8 节 control 段改为显式 --world-atlas-budget-mb 80（不再 sed 改 world_tile_atlas.h 重编译）：
#    3 批纯 albedo 总计 156 MiB，单批 64 tiles 约 68 MiB，80 MiB 保证稳定截断为 tiled=64 / refused=77
```

### 3.3 代码 3：`world-geometry-hole-check.sh` 跨地图通用契约（适配 `cp_sultry_b8a`）
- **所有地图通用不变式**：① `true_bsp_void == 0`（任何 `unexplained` 像素必须全部落在 `skipped-brush` / `nodraw` / `prop_static` 具名桶中）；② `world_geometry_probe` 与 `sky-ids.bmp` 抽样点 100% 一致；③ 变异 M1/M2 必红。
- **`pl_odyssey` 专属断言解绑**：仅当 `MAP == "pl_odyssey"` 时断言 `degenerate == 1`、`saturated == 1` 与固定 `seam id`；在 `cp_sultry_b8a` 上改为断言 `skyFaceCoverage > 0 && degenerate == 0`（天空掩码有效且非退化）。

## 四、基于 `599d3fe` 的执行顺序（可直接发给 `lead`）

1. **Step A（定位 Step 28 `unexplained=341`）**：独立 worktree 接入 §3.1 `skippedAuditTriangles`，对 `cp_sultry_b8a` 跑射线归因并输出四桶读数。若 `true_bsp_void > 0` 当场修 `bsp_map.cpp`；若 `== 0` 则按 §3.3 改写 `world-geometry-hole-check.sh` 跨地图契约并转绿。
2. **Step B（排查 Step 29 `face-trace 0/0` 并打绿 world 半场）**：
   - 优先查 `git show b1f8721` 与 `gpu: world face-trace` 触发路径，定位并修复 `--debug-camera + --world-face-trace` 零输出回归；
   - 修 `D-51` + 新增 `--world-atlas-budget-mb`，将 `material-coverage-check.sh` 的 `242109` 改 `242361`、control 段改 `--world-atlas-budget-mb 80`，确认恢复 `tiled=64 / refused=77`；
   - 验证 `bsp_map.cpp` 补入 `SURF_HINT(256)/SURF_SKIP(512)` 过滤后两族 pin 仍 `SAME`。
3. **Step C（合入与整链冲刺）**：上述改动过两族 pin `SAME` + 变异必红后由 F 合入 `task/merge-all`，重跑完整 `verify-all.sh`（30 步）与 `verify-release` 冲刺 `D-21` 全绿。